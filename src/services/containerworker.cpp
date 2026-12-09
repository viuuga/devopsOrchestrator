#include "containerworker.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStringList>
#include <QVariant>

#include "commandrunner.h"

ContainerWorker::ContainerWorker(QObject *parent)
    : QObject(parent)
{
    // QProcess нельзя запускать здесь: конструктор выполняется в
    // интерфейсном потоке. Доступность движков проверяется в
    // pollContainers() уже в фоновом потоке.
}

bool ContainerWorker::dockerAvailable() const
{
    return m_dockerAvailable;
}

bool ContainerWorker::podmanAvailable() const
{
    return m_podmanAvailable;
}

bool ContainerWorker::commandSucceeds(const QString &program,
                                      const QStringList &arguments,
                                      int timeoutMs)
{
    QProcess process;
    CommandRunner::start(process, program, arguments);

    // При запуске от sudo `waitForStarted` не гарантирует, что сама команда
    // существует и отработала: sudo стартует в любом случае. Проверяем код
    // возврата после завершения.
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }

    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

void ContainerWorker::refreshAvailability()
{
    m_dockerAvailable = false;
    m_podmanAvailable = false;

    m_dockerAvailable = commandSucceeds(QStringLiteral("docker"),
                                        QStringList() << QStringLiteral("--version"),
                                        5000);
    m_podmanAvailable = commandSucceeds(QStringLiteral("podman"),
                                        QStringList() << QStringLiteral("--version"),
                                        5000);
}

QVector<ContainerInfo> ContainerWorker::parseContainerList(
    const QByteArray &output, const QString &engine)
{
    QVector<ContainerInfo> list;

    const QLatin1String newline("\n");
    int start = 0;
    while (start < output.size()) {
        int end = output.indexOf(newline, start);
        if (end < 0)
            end = output.size();

        QByteArray line = output.mid(start, end - start).trimmed();
        start = end + 1;
        if (line.isEmpty())
            continue;

        QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isNull() || !doc.isObject())
            continue;

        const QJsonObject obj = doc.object();

        ContainerInfo container;
        container.engine = engine;

        const QJsonValue idValue = obj.value(QStringLiteral("Id"));
        container.id = idValue.isString() ? idValue.toString() : QString();

        const QJsonValue namesValue = obj.value(QStringLiteral("Names"));
        QString name;
        if (namesValue.isArray()) {
            const QJsonArray names = namesValue.toArray();
            if (!names.isEmpty() && names.first().isString())
                name = names.first().toString();
        } else if (namesValue.isString()) {
            name = namesValue.toString();
        }
        container.name = name;

        const QJsonValue imageValue = obj.value(QStringLiteral("Image"));
        container.image = imageValue.isString() ? imageValue.toString() : QString();

        const QJsonValue stateValue = obj.value(QStringLiteral("State"));
        container.state = stateValue.isString() ? stateValue.toString() : QString();

        const QJsonValue statusValue = obj.value(QStringLiteral("Status"));
        container.status = statusValue.isString() ? statusValue.toString() : QString();

        if (container.id.isEmpty() && container.name.isEmpty())
            continue;

        list.append(container);
    }
    return list;
}

void ContainerWorker::pollContainers()
{
    if (!CommandRunner::credentialsReady()) {
        emit containersPolled({}, false, false);
        return;
    }

    refreshAvailability();

    QVector<ContainerInfo> all;

    if (m_dockerAvailable) {
        QProcess process;
        CommandRunner::start(process, QStringLiteral("docker"),
                             QStringList() << QStringLiteral("ps")
                                           << QStringLiteral("-a")
                                           << QStringLiteral("--format")
                                           << QStringLiteral("{{json .}}"));
        if (process.waitForFinished(30000))
            all.append(parseContainerList(
                process.readAllStandardOutput(), QStringLiteral("docker")));
        else {
            process.kill();
            emit errorOccurred(tr("Опрос docker не завершился за отведённое время."));
        }
    }

    if (m_podmanAvailable) {
        QProcess process;
        CommandRunner::start(process, QStringLiteral("podman"),
                             QStringList() << QStringLiteral("ps")
                                           << QStringLiteral("-a")
                                           << QStringLiteral("--format")
                                           << QStringLiteral("{{json .}}"));
        if (process.waitForFinished(30000))
            all.append(parseContainerList(
                process.readAllStandardOutput(), QStringLiteral("podman")));
        else {
            process.kill();
            emit errorOccurred(tr("Опрос podman не завершился за отведённое время."));
        }
    }

    emit containersPolled(all, m_dockerAvailable, m_podmanAvailable);
}

void ContainerWorker::containerAction(const QString &engine,
                                      const QString &action,
                                      const QString &identifier)
{
    if (!CommandRunner::credentialsReady()) {
        emit containerActionFinished(false, tr("Требуется пароль sudo."));
        return;
    }

    if (engine != QStringLiteral("docker") && engine != QStringLiteral("podman")) {
        emit containerActionFinished(false, tr("Неизвестный движок контейнеров: %1").arg(engine));
        return;
    }

    const QStringList actions = {
        QStringLiteral("start"), QStringLiteral("stop"),
        QStringLiteral("restart"), QStringLiteral("rm")
    };
    if (!actions.contains(action)) {
        emit containerActionFinished(false, tr("Неизвестное действие: %1").arg(action));
        return;
    }

    QProcess process;
    CommandRunner::start(process, engine, QStringList() << action << identifier);

    if (!process.waitForStarted(10000)) {
        emit containerActionFinished(
            false, tr("Не удалось запустить %1: %2").arg(engine, process.errorString()));
        return;
    }

    if (!process.waitForFinished(60000)) {
        process.kill();
        process.waitForFinished(5000);
        emit containerActionFinished(
            false, tr("Действие %1 %2 не завершилось за отведённое время.")
                .arg(action, identifier));
        return;
    }

    const QByteArray stderrOutput = process.readAllStandardError();
    const bool success = process.exitCode() == 0
        && process.exitStatus() == QProcess::NormalExit;

    QString message;
    if (success) {
        message = tr("Контейнер %1: действие %2 выполнено.").arg(identifier, action);
    } else if (!stderrOutput.isEmpty()) {
        message = QString::fromLocal8Bit(stderrOutput).trimmed();
        if (message.isEmpty())
            message = tr("Действие %1 для контейнера %2 не выполнено.")
                .arg(action, identifier);
    } else {
        message = tr("Действие %1 для контейнера %2 не выполнено (код %3).")
            .arg(action, identifier).arg(process.exitCode());
    }

    emit containerActionFinished(success, message);
}
bool ContainerWorker::runSync(const QString &program,
                              const QStringList &arguments,
                              int timeoutMs,
                              QByteArray *stdOut,
                              QByteArray *stdErr)
{
    QProcess process;
    CommandRunner::start(process, program, arguments);

    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }

    if (stdOut)
        *stdOut = process.readAllStandardOutput();
    if (stdErr)
        *stdErr = process.readAllStandardError();

    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

QVariantList ContainerWorker::parseImageList(const QByteArray &output,
                                             const QString &engine) const
{
    QVariantList list;

    auto appendImage = [&](const QJsonObject &obj) {
        QVariantMap map;
        map.insert(QStringLiteral("engine"), engine);

        QString repository = obj.value(QStringLiteral("Repository")).toString();
        if (repository.isEmpty())
            repository = obj.value(QStringLiteral("RepositoryName")).toString();
        QString tag = obj.value(QStringLiteral("Tag")).toString();

        QString name;
        const QJsonValue namesValue = obj.value(QStringLiteral("Names"));
        if (namesValue.isArray() && !namesValue.toArray().isEmpty()
            && namesValue.toArray().first().isString()) {
            name = namesValue.toArray().first().toString();
        } else if (namesValue.isString()) {
            name = namesValue.toString();
        }

        if (name.isEmpty())
            name = obj.value(QStringLiteral("Name")).toString();
        if (name.isEmpty())
            name = obj.value(QStringLiteral("ImageName")).toString();

        if (name.isEmpty() && !repository.isEmpty() && repository != QStringLiteral("<none>")) {
            name = repository;
            if (!tag.isEmpty() && tag != QStringLiteral("<none>"))
                name += QStringLiteral(":") + tag;
        }

        QString id = obj.value(QStringLiteral("ID")).toString();
        if (id.isEmpty())
            id = obj.value(QStringLiteral("Id")).toString();
        if (id.isEmpty())
            id = obj.value(QStringLiteral("ImageID")).toString();

        map.insert(QStringLiteral("name"), name);
        map.insert(QStringLiteral("image"), name);
        map.insert(QStringLiteral("repository"), repository);
        map.insert(QStringLiteral("tag"), tag);
        map.insert(QStringLiteral("id"), id);
        map.insert(QStringLiteral("size"), obj.value(QStringLiteral("Size")).toVariant());

        list.append(map);
    };

    const QByteArray trimmed = output.trimmed();
    if (trimmed.isEmpty())
        return list;

    // Podman `--format json` отдаёт массив.
    if (trimmed.startsWith('[')) {
        QJsonParseError error;
        const QJsonDocument doc = QJsonDocument::fromJson(trimmed, &error);
        if (!doc.isNull() && doc.isArray()) {
            for (const QJsonValue &value : doc.array()) {
                if (value.isObject())
                    appendImage(value.toObject());
            }
            return list;
        }
    }

    // JSON-lines: по одному объекту на строку.
    const QLatin1String newline("\n");
    int start = 0;
    while (start < output.size()) {
        int end = output.indexOf(newline, start);
        if (end < 0)
            end = output.size();
        QByteArray line = output.mid(start, end - start).trimmed();
        start = end + 1;
        if (line.isEmpty())
            continue;
        QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isNull() || !doc.isObject())
            continue;
        appendImage(doc.object());
    }
    return list;
}

void ContainerWorker::listImages()
{
    refreshAvailability();
    QVariantList all;

    auto collect = [&](const QString &engine, const QStringList &args) {
        QByteArray out;
        if (!runSync(engine, args, 15000, &out, nullptr))
            return;
        const QVariantList images = parseImageList(out, engine);
        for (const QVariant &image : images)
            all.append(image);
    };

    if (m_dockerAvailable) {
        collect(QStringLiteral("docker"),
                QStringList() << QStringLiteral("images")
                              << QStringLiteral("--format")
                              << QStringLiteral("{{json .}}"));
    }
    if (m_podmanAvailable) {
        collect(QStringLiteral("podman"),
                QStringList() << QStringLiteral("images")
                              << QStringLiteral("--format")
                              << QStringLiteral("json"));
        // На случай сборок podman без `--format json` — fallback на {{json .}}.
        if (all.isEmpty()) {
            collect(QStringLiteral("podman"),
                    QStringList() << QStringLiteral("images")
                                  << QStringLiteral("--format")
                                  << QStringLiteral("{{json .}}"));
        }
    }

    emit imagesListed(all);
}

void ContainerWorker::pullImage(const QString &engine, const QString &image)
{
    if (engine != QStringLiteral("docker") && engine != QStringLiteral("podman")) {
        emit imagePulled(false, tr("Неизвестный движок контейнеров: %1").arg(engine));
        return;
    }
    if (image.trimmed().isEmpty()) {
        emit imagePulled(false, tr("Укажите образ (например, nginx:latest или docker.io/library/nginx)."));
        return;
    }

    QByteArray err;
    const bool ok = runSync(engine, QStringList() << QStringLiteral("pull") << image.trimmed(),
                            300000, nullptr, &err);
    if (ok) {
        emit imagePulled(true, tr("Образ %1 загружен через %2.").arg(image.trimmed(), engine));
    } else {
        emit imagePulled(false, QString::fromLocal8Bit(err).trimmed().isEmpty()
                                    ? tr("Не удалось загрузить образ %1.").arg(image.trimmed())
                                    : QString::fromLocal8Bit(err).trimmed());
    }
}

void ContainerWorker::createContainer(const QString &engine,
                                      const QString &image,
                                      const QString &name,
                                      const QString &dockerfilePath,
                                      const QString &buildContext)
{
    if (engine != QStringLiteral("docker") && engine != QStringLiteral("podman")) {
        emit containerCreated(false, tr("Неизвестный движок контейнеров: %1").arg(engine));
        return;
    }
    if (image.trimmed().isEmpty()) {
        emit containerCreated(false, tr("Укажите образ для создания контейнера."));
        return;
    }

    QString imageToCreate = image.trimmed();
    const QString containerName = name.trimmed().isEmpty()
        ? imageToCreate.section(QLatin1Char('/'), -1).section(QLatin1Char(':'), 0, 0)
        : name.trimmed();

    // Необязательная модификация через Dockerfile.
    if (!dockerfilePath.trimmed().isEmpty()) {
        const QString dockerfile = dockerfilePath.trimmed();
        QString context = buildContext.trimmed();
        if (context.isEmpty())
            context = QFileInfo(dockerfile).path();

        const QString buildTag = containerName + QStringLiteral("-image");
        QByteArray err;
        const bool built = runSync(engine,
                                   QStringList() << QStringLiteral("build")
                                                 << QStringLiteral("-t") << buildTag
                                                 << QStringLiteral("-f") << dockerfile
                                                 << context,
                                   600000, nullptr, &err);
        if (!built) {
            emit containerCreated(false, QString::fromLocal8Bit(err).trimmed().isEmpty()
                                           ? tr("Не удалось собрать образ из Dockerfile.")
                                           : QString::fromLocal8Bit(err).trimmed());
            return;
        }
        imageToCreate = buildTag;
    }

    QByteArray err;
    const bool ok = runSync(engine,
                            QStringList() << QStringLiteral("create")
                                          << QStringLiteral("--name") << containerName
                                          << imageToCreate,
                            120000, nullptr, &err);
    if (ok) {
        emit containerCreated(true, tr("Контейнер %1 создан из образа %2.")
                                      .arg(containerName, imageToCreate));
    } else {
        emit containerCreated(false, QString::fromLocal8Bit(err).trimmed().isEmpty()
                                         ? tr("Не удалось создать контейнер %1.").arg(containerName)
                                         : QString::fromLocal8Bit(err).trimmed());
    }
}

void ContainerWorker::scriptExistsInContainer(const QString &requestId,
                                              const QString &engine,
                                              const QString &identifier,
                                              const QString &containerPath)
{
    if ((engine != QStringLiteral("docker") && engine != QStringLiteral("podman"))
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

void ContainerWorker::copyScriptToContainer(const QString &engine,
                                            const QString &identifier,
                                            const QString &hostPath,
                                            const QString &containerPath)
{
    if ((engine != QStringLiteral("docker") && engine != QStringLiteral("podman"))
        || identifier.isEmpty() || hostPath.isEmpty() || containerPath.isEmpty()) {
        emit scriptCopied(false, tr("Некорректный контейнер, файл или путь."));
        return;
    }
    if (!QFileInfo::exists(hostPath)) {
        emit scriptCopied(false, tr("Файл скрипта не найден на хосте: %1").arg(hostPath));
        return;
    }

    // Создать каталог назначения внутри контейнера (если есть mkdir).
    const QString parent = QFileInfo(containerPath).path();
    if (!parent.isEmpty() && parent != QStringLiteral(".")) {
        runSync(engine,
                QStringList() << QStringLiteral("exec") << identifier
                              << QStringLiteral("mkdir") << QStringLiteral("-p") << parent,
                15000, nullptr, nullptr);
    }

    QByteArray err;
    bool ok = runSync(engine,
                      QStringList() << QStringLiteral("cp") << hostPath
                                    << (identifier + QStringLiteral(":") + containerPath),
                      60000, nullptr, &err);
    if (ok) {
        // Сделать скрипт исполняемым внутри контейнера.
        runSync(engine,
                QStringList() << QStringLiteral("exec") << identifier
                              << QStringLiteral("chmod") << QStringLiteral("+x") << containerPath,
                15000, nullptr, nullptr);
    }

    if (ok) {
        emit scriptCopied(true, tr("Скрипт скопирован в контейнер по пути %1.").arg(containerPath));
    } else {
        emit scriptCopied(false, QString::fromLocal8Bit(err).trimmed().isEmpty()
                                     ? tr("Не удалось скопировать скрипт в контейнер.")
                                     : QString::fromLocal8Bit(err).trimmed());
    }
}

void ContainerWorker::runContainerScript(const QString &engine,
                                         const QString &identifier,
                                         const QString &containerPath)
{
    if ((engine != QStringLiteral("docker") && engine != QStringLiteral("podman"))
        || identifier.isEmpty() || containerPath.isEmpty()) {
        emit containerScriptFinished(false, tr("Некорректный контейнер или путь."), QString());
        return;
    }

    QProcess process;
    CommandRunner::start(process, engine,
                         QStringList() << QStringLiteral("exec") << identifier
                                       << QStringLiteral("bash") << containerPath);
    if (!process.waitForFinished(300000)) {
        process.kill();
        process.waitForFinished(1000);
        emit containerScriptFinished(false, tr("Скрипт в контейнере не завершился за отведённое время."),
                                     QString::fromLocal8Bit(process.readAllStandardOutput()));
        return;
    }

    const QString output = QString::fromLocal8Bit(process.readAllStandardOutput())
                           + QString::fromLocal8Bit(process.readAllStandardError());
    const bool ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    emit containerScriptFinished(ok,
                                 ok ? tr("Скрипт в контейнере выполнен.")
                                    : tr("Скрипт в контейнере завершился с ошибкой (код %1).").arg(process.exitCode()),
                                 output);
}
