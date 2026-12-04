#include "containerworker.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStringList>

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
