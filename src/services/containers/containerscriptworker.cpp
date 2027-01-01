#include "services/containers/containerscriptworker.h"

#include <QFileInfo>
#include <QProcess>
#include <QStringList>

#include "services/containers/containerprocess.h"
#include "services/process/commandrunner.h"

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

    // Создать каталог назначения внутри контейнера (если есть mkdir).
    const QString parent = QFileInfo(containerPath).path();
    if (!parent.isEmpty() && parent != QStringLiteral(".")) {
        ContainerProcess::runSync(engine,
                QStringList() << QStringLiteral("exec") << identifier
                              << QStringLiteral("mkdir") << QStringLiteral("-p") << parent,
                15000, nullptr, nullptr);
    }

    QByteArray err;
    bool ok = ContainerProcess::runSync(engine,
                      QStringList() << QStringLiteral("cp") << hostPath
                                    << (identifier + QStringLiteral(":") + containerPath),
                      60000, nullptr, &err);
    if (ok) {
        // Сделать скрипт исполняемым внутри контейнера.
        ContainerProcess::runSync(engine,
                QStringList() << QStringLiteral("exec") << identifier
                              << QStringLiteral("chmod") << QStringLiteral("+x") << containerPath,
                15000, nullptr, nullptr);
    }

    if (ok) {
        emit scriptCopied(true, tr("Скрипт скопирован в контейнер по пути %1.").arg(containerPath));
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

    QProcess process;
    CommandRunner::start(process, engine,
                         QStringList() << QStringLiteral("exec") << identifier
                                       << QStringLiteral("bash") << containerPath);
    if (!process.waitForFinished(300000)) {
        process.kill();
        process.waitForFinished(1000);
        const QString output = QString::fromLocal8Bit(process.readAllStandardOutput())
                               + QString::fromLocal8Bit(process.readAllStandardError());
        emit containerScriptFinished(false, tr("Скрипт в контейнере не завершился за отведённое время."),
                                     output);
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
