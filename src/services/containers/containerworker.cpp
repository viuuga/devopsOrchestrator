#include "services/containers/containerworker.h"

#include <QProcess>
#include <QStringList>

#include "services/containers/containerparser.h"
#include "services/containers/containerprocess.h"
#include "services/process/commandrunner.h"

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

void ContainerWorker::refreshAvailability()
{
    m_dockerAvailable = ContainerProcess::commandSucceeds(
        QStringLiteral("docker"), QStringList() << QStringLiteral("--version"), 5000);
    m_podmanAvailable = ContainerProcess::commandSucceeds(
        QStringLiteral("podman"), QStringList() << QStringLiteral("--version"), 5000);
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
        if (!process.waitForFinished(30000)) {
            process.kill();
            process.waitForFinished(1000);
            emit errorOccurred(tr("Опрос docker не завершился за отведённое время."));
        } else if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0) {
            all.append(ContainerParser::parseContainerList(
                process.readAllStandardOutput(), QStringLiteral("docker")));
        } else {
            const QString err = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
            emit errorOccurred(err.isEmpty()
                                   ? tr("Команда docker ps завершилась с ошибкой.")
                                   : err);
        }
    }

    if (m_podmanAvailable) {
        QProcess process;
        CommandRunner::start(process, QStringLiteral("podman"),
                             QStringList() << QStringLiteral("ps")
                                           << QStringLiteral("-a")
                                           << QStringLiteral("--format")
                                           << QStringLiteral("{{json .}}"));
        if (!process.waitForFinished(30000)) {
            process.kill();
            process.waitForFinished(1000);
            emit errorOccurred(tr("Опрос podman не завершился за отведённое время."));
        } else if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0) {
            all.append(ContainerParser::parseContainerList(
                process.readAllStandardOutput(), QStringLiteral("podman")));
        } else {
            const QString err = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
            emit errorOccurred(err.isEmpty()
                                   ? tr("Команда podman ps завершилась с ошибкой.")
                                   : err);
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

    if (!ContainerProcess::isSupportedEngine(engine)) {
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
