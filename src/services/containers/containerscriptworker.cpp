#include "services/containers/containerscriptworker.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QStringList>
#include <QTemporaryFile>
#include <QVariantMap>
#include <algorithm>

#include "services/containers/containerprocess.h"
#include "services/process/commandrunner.h"

namespace {

QString normalizedContainerPath(const QString &raw)
{
    QString path = raw.trimmed();
    if (path.isEmpty())
        return QStringLiteral("/");
    while (path.size() > 1 && path.endsWith(QLatin1Char('/')))
        path.chop(1);
    if (!path.startsWith(QLatin1Char('/')))
        path.prepend(QLatin1Char('/'));
    return path;
}

QString joinContainerPath(const QString &dir, const QString &name)
{
    if (dir == QLatin1String("/"))
        return QLatin1Char('/') + name;
    return dir + QLatin1Char('/') + name;
}

} // namespace

ContainerScriptWorker::ContainerScriptWorker(QObject *parent)
    : QObject(parent)
{
}

void ContainerScriptWorker::scriptExistsInContainer(const QString &requestId,
                                              const QString &engine,
                                              const QString &identifier,
                                              const QString &containerPath)
{
    if (!ContainerProcess::isSupportedEngine(engine)
        || identifier.isEmpty() || containerPath.isEmpty()) {
        emit scriptExistenceChecked(requestId, false, tr("Некорректный контейнер или путь."));
        return;
    }

    // docker/podman cp container:path -  — вернёт код 0, если файл существует.
    QProcess process;
    CommandRunner::start(process, engine,
                         QStringList() << QStringLiteral("cp")
                                       << (identifier + QStringLiteral(":") + containerPath)
                                       << QStringLiteral("-"));
    if (!process.waitForFinished(15000)) {
        process.kill();
        process.waitForFinished(1000);
        emit scriptExistenceChecked(requestId, false, tr("Проверка пути в контейнере не завершилась."));
        return;
    }

    const bool exists = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    emit scriptExistenceChecked(requestId, exists,
                                exists ? tr("Скрипт по пути %1 в контейнере найден.").arg(containerPath)
                                       : tr("Скрипта по пути %1 в контейнере нет.").arg(containerPath));
}

void ContainerScriptWorker::copyScriptToContainer(const QString &engine,
                                            const QString &identifier,
                                            const QString &hostPath,
                                            const QString &containerPath)
{
    if (!ContainerProcess::isSupportedEngine(engine)
        || identifier.isEmpty() || hostPath.isEmpty() || containerPath.isEmpty()) {
        emit scriptCopied(false, tr("Некорректный контейнер, файл или путь."));
        return;
    }
    if (!QFileInfo::exists(hostPath)) {
        emit scriptCopied(false, tr("Файл скрипта не найден на хосте: %1").arg(hostPath));
        return;
    }

    QString targetPath = containerPath.trimmed();
    if (targetPath.endsWith(QLatin1Char('/')))
        targetPath += QFileInfo(hostPath).fileName();

    // Создать каталог назначения внутри контейнера (если есть mkdir).
    const QString parent = QFileInfo(targetPath).path();
    if (!parent.isEmpty() && parent != QStringLiteral(".")) {
        ContainerProcess::runSync(engine,
                QStringList() << QStringLiteral("exec") << identifier
                              << QStringLiteral("mkdir") << QStringLiteral("-p") << parent,
                15000, nullptr, nullptr);
    }

    QByteArray err;
    bool ok = ContainerProcess::runSync(engine,
                      QStringList() << QStringLiteral("cp") << hostPath
                                    << (identifier + QStringLiteral(":") + targetPath),
                      60000, nullptr, &err);
    if (ok) {
        // Сделать скрипт исполняемым внутри контейнера.
        ContainerProcess::runSync(engine,
                QStringList() << QStringLiteral("exec") << identifier
                              << QStringLiteral("chmod") << QStringLiteral("+x") << targetPath,
                15000, nullptr, nullptr);
    }

    if (ok) {
        emit scriptCopied(true, tr("Скрипт скопирован в контейнер по пути %1.").arg(targetPath));
    } else {
        emit scriptCopied(false, ContainerProcess::decoded(err).isEmpty()
                                     ? tr("Не удалось скопировать скрипт в контейнер.")
                                     : ContainerProcess::decoded(err));
    }
}

void ContainerScriptWorker::runContainerScript(const QString &engine,
                                         const QString &identifier,
                                         const QString &containerPath)
{
    if (!ContainerProcess::isSupportedEngine(engine)
        || identifier.isEmpty() || containerPath.isEmpty()) {
        emit containerScriptFinished(false, tr("Некорректный контейнер или путь."), QString());
        return;
    }

    emit containerScriptStarted(containerPath);

    QString combinedOutput;
    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);

    auto readStdout = [&]() {
        const QString chunk = QString::fromLocal8Bit(process.readAllStandardOutput());
        if (!chunk.isEmpty()) {
            combinedOutput += chunk;
            emit containerScriptOutput(QStringLiteral("stdout"), chunk);
        }
    };
    auto readStderr = [&]() {
        const QString chunk = QString::fromLocal8Bit(process.readAllStandardError());
        if (!chunk.isEmpty()) {
            combinedOutput += chunk;
            emit containerScriptOutput(QStringLiteral("stderr"), chunk);
        }
    };

    CommandRunner::start(process, engine,
                         QStringList() << QStringLiteral("exec") << identifier
                                       << QStringLiteral("bash") << containerPath);

    if (!process.waitForStarted(10000)) {
        const QString err = tr("Не удалось запустить скрипт в контейнере: %1")
                                .arg(process.errorString());
        emit containerScriptOutput(QStringLiteral("stderr"), err + QLatin1Char('\n'));
        emit containerScriptFinished(false, err, err);
        return;
    }

    QElapsedTimer timer;
    timer.start();
    bool timedOut = false;

    while (process.state() != QProcess::NotRunning) {
        process.waitForReadyRead(100);
        readStdout();
        readStderr();
        if (timer.elapsed() > 300000) {
            timedOut = true;
            process.kill();
            process.waitForFinished(1000);
            break;
        }
    }

    readStdout();
    readStderr();

    if (timedOut) {
        emit containerScriptFinished(false,
                                     tr("Скрипт в контейнере не завершился за отведённое время."),
                                     combinedOutput);
        return;
    }

    const bool ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    emit containerScriptFinished(ok,
                                 ok ? tr("Скрипт в контейнере выполнен (код 0).")
                                    : tr("Скрипт в контейнере завершился с ошибкой (код %1).")
                                          .arg(process.exitCode()),
                                 combinedOutput);
}

void ContainerScriptWorker::listDirectory(const QString &engine,
                                          const QString &identifier,
                                          const QString &path)
{
    const QString target = normalizedContainerPath(path);
    if (!ContainerProcess::isSupportedEngine(engine) || identifier.isEmpty()) {
        emit directoryListed(false, target, {}, tr("Некорректный контейнер."));
        return;
    }

    const QString shellScript = QStringLiteral(
        "cd \"$1\" 2>/dev/null || exit 1\n"
        "for f in .* *; do\n"
        "  [ \"$f\" = \".\" ] || [ \"$f\" = \"..\" ] && continue\n"
        "  [ -e \"$f\" ] || [ -L \"$f\" ] || continue\n"
        "  if [ -d \"$f\" ]; then t=\"d\"; s=0; else t=\"f\"; s=$(stat -c '%s' \"$f\" 2>/dev/null || echo 0); fi\n"
        "  printf '%s\\t%s\\t%s\\n' \"$t\" \"$s\" \"$f\"\n"
        "done\n");

    QByteArray out;
    QByteArray err;
    const bool ok = ContainerProcess::runSync(
        engine,
        QStringList() << QStringLiteral("exec") << identifier
                      << QStringLiteral("sh") << QStringLiteral("-c")
                      << shellScript << QStringLiteral("--") << target,
        15000, &out, &err);

    if (!ok) {
        const QString errText = ContainerProcess::decoded(err);
        emit directoryListed(false, target, {},
                             errText.isEmpty()
                                 ? tr("Не удалось открыть каталог %1 (убедитесь, что контейнер запущен).")
                                       .arg(target)
                                 : errText);
        return;
    }

    QVariantList entries;
    const QStringList lines = QString::fromUtf8(out).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const int tab1 = line.indexOf(QLatin1Char('\t'));
        const int tab2 = tab1 >= 0 ? line.indexOf(QLatin1Char('\t'), tab1 + 1) : -1;
        if (tab1 < 0 || tab2 < 0)
            continue;

        const bool isDir = line.left(tab1) == QLatin1String("d");
        const qint64 size = line.mid(tab1 + 1, tab2 - tab1 - 1).toLongLong();
        const QString name = line.mid(tab2 + 1);
        if (name.isEmpty())
            continue;

        QVariantMap item;
        item.insert(QStringLiteral("name"), name);
        item.insert(QStringLiteral("fullPath"), joinContainerPath(target, name));
        item.insert(QStringLiteral("isDir"), isDir);
        item.insert(QStringLiteral("size"), size);
        item.insert(QStringLiteral("isScript"),
                    !isDir && name.endsWith(QLatin1String(".sh"), Qt::CaseInsensitive));
        entries.append(item);
    }

    std::sort(entries.begin(), entries.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap ma = a.toMap();
        const QVariantMap mb = b.toMap();
        const bool dirA = ma.value(QStringLiteral("isDir")).toBool();
        const bool dirB = mb.value(QStringLiteral("isDir")).toBool();
        if (dirA != dirB)
            return dirA;
        return QString::compare(ma.value(QStringLiteral("name")).toString(),
                                mb.value(QStringLiteral("name")).toString(),
                                Qt::CaseInsensitive) < 0;
    });

    emit directoryListed(true, target, entries, QString());
}

void ContainerScriptWorker::readFileInContainer(const QString &engine,
                                                const QString &identifier,
                                                const QString &filePath)
{
    const QString target = normalizedContainerPath(filePath);
    if (!ContainerProcess::isSupportedEngine(engine) || identifier.isEmpty() || target == QLatin1String("/")) {
        emit fileRead(false, target, QString(), tr("Некорректный путь к файлу."));
        return;
    }

    QByteArray out;
    QByteArray err;
    const bool ok = ContainerProcess::runSync(
        engine,
        QStringList() << QStringLiteral("exec") << identifier
                      << QStringLiteral("cat") << target,
        15000, &out, &err);
    if (!ok) {
        const QString errText = ContainerProcess::decoded(err);
        emit fileRead(false, target, QString(),
                      errText.isEmpty()
                          ? tr("Не удалось прочитать файл %1.").arg(target)
                          : errText);
        return;
    }

    emit fileRead(true, target, QString::fromUtf8(out), QString());
}

void ContainerScriptWorker::writeFileInContainer(const QString &engine,
                                                 const QString &identifier,
                                                 const QString &filePath,
                                                 const QString &content)
{
    const QString target = normalizedContainerPath(filePath);
    if (!ContainerProcess::isSupportedEngine(engine) || identifier.isEmpty() || target == QLatin1String("/")) {
        emit fileWritten(false, target, tr("Некорректный путь к файлу."));
        return;
    }

    const QString parent = QFileInfo(target).path();
    if (!parent.isEmpty() && parent != QStringLiteral(".")) {
        ContainerProcess::runSync(
            engine,
            QStringList() << QStringLiteral("exec") << identifier
                          << QStringLiteral("mkdir") << QStringLiteral("-p") << parent,
            15000, nullptr, nullptr);
    }

    QTemporaryFile tmpFile;
    if (!tmpFile.open()) {
        emit fileWritten(false, target, tr("Не удалось создать временный файл для записи."));
        return;
    }
    const QByteArray encoded = content.toUtf8();
    const qint64 written = tmpFile.write(encoded);
    tmpFile.flush();
    tmpFile.close();
    if (written != encoded.size()) {
        emit fileWritten(false, target, tr("Не удалось записать содержимое во временный файл."));
        return;
    }

    QByteArray err;
    const bool ok = ContainerProcess::runSync(
        engine,
        QStringList() << QStringLiteral("cp") << tmpFile.fileName()
                      << (identifier + QLatin1Char(':') + target),
        30000, nullptr, &err);
    if (ok && target.endsWith(QLatin1String(".sh"), Qt::CaseInsensitive)) {
        ContainerProcess::runSync(
            engine,
            QStringList() << QStringLiteral("exec") << identifier
                          << QStringLiteral("chmod") << QStringLiteral("+x") << target,
            10000, nullptr, nullptr);
    }

    if (!ok) {
        const QString errText = ContainerProcess::decoded(err);
        emit fileWritten(false, target,
                         errText.isEmpty()
                             ? tr("Не удалось сохранить файл %1.").arg(target)
                             : errText);
        return;
    }

    emit fileWritten(true, target, QString());
}

void ContainerScriptWorker::createDirectoryInContainer(const QString &engine,
                                                       const QString &identifier,
                                                       const QString &dirPath)
{
    const QString target = normalizedContainerPath(dirPath);
    if (!ContainerProcess::isSupportedEngine(engine) || identifier.isEmpty() || target == QLatin1String("/")) {
        emit entryCreated(false, target, tr("Некорректный путь к каталогу."));
        return;
    }

    QByteArray err;
    const bool ok = ContainerProcess::runSync(
        engine,
        QStringList() << QStringLiteral("exec") << identifier
                      << QStringLiteral("mkdir") << QStringLiteral("-p") << target,
        15000, nullptr, &err);
    if (!ok) {
        const QString errText = ContainerProcess::decoded(err);
        emit entryCreated(false, target,
                          errText.isEmpty()
                              ? tr("Не удалось создать каталог %1.").arg(target)
                              : errText);
        return;
    }

    emit entryCreated(true, target, QString());
}

void ContainerScriptWorker::deleteEntryInContainer(const QString &engine,
                                                   const QString &identifier,
                                                   const QString &path)
{
    const QString target = normalizedContainerPath(path);
    if (!ContainerProcess::isSupportedEngine(engine) || identifier.isEmpty() || target == QLatin1String("/")) {
        emit entryDeleted(false, target, tr("Удаление корневого каталога запрещено."));
        return;
    }

    QByteArray err;
    const bool ok = ContainerProcess::runSync(
        engine,
        QStringList() << QStringLiteral("exec") << identifier
                      << QStringLiteral("rm") << QStringLiteral("-rf") << target,
        15000, nullptr, &err);
    if (!ok) {
        const QString errText = ContainerProcess::decoded(err);
        emit entryDeleted(false, target,
                          errText.isEmpty()
                              ? tr("Не удалось удалить %1.").arg(target)
                              : errText);
        return;
    }

    emit entryDeleted(true, target, QString());
}
