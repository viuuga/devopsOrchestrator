#include "services/system/serviceaction.h"

#include "services/process/commandrunner.h"
#include "services/system/systemctl.h"

namespace {

constexpr int actionTimeoutMs = 30000;

QString decoded(const QByteArray &data)
{
    return QString::fromLocal8Bit(data).trimmed();
}

} // namespace

ServiceAction::ServiceAction(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::SeparateChannels);
    m_timeoutTimer.setSingleShot(true);

    connect(&m_process, &QProcess::finished,
            this, &ServiceAction::onProcessFinished);
    connect(&m_process, &QProcess::errorOccurred,
            this, &ServiceAction::onProcessError);
    connect(&m_timeoutTimer, &QTimer::timeout,
            this, &ServiceAction::onActionTimeout);
}

void ServiceAction::run(const QString &action, const QString &unitName)
{
    if (m_running || action.isEmpty() || unitName.isEmpty())
        return;

    if (!Systemctl::isAvailable()) {
        emit completed(false, tr("systemctl не найден."));
        return;
    }

    if (!CommandRunner::credentialsReady()) {
        emit completed(false, tr("Требуется пароль sudo."));
        return;
    }

    m_running = true;

    const QStringList arguments = Systemctl::actionArguments(action, unitName);
    CommandRunner::start(m_process, Systemctl::executable(), arguments);
    m_timeoutTimer.start(actionTimeoutMs);
}

void ServiceAction::stop()
{
    if (!m_running)
        return;

    m_running = false;
    m_timeoutTimer.stop();

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(500);
    }
}

void ServiceAction::onProcessFinished(int exitCode,
                                      QProcess::ExitStatus exitStatus)
{
    if (!m_running)
        return;

    m_timeoutTimer.stop();
    m_running = false;

    const QByteArray output = m_process.readAllStandardOutput();
    const QByteArray errors = m_process.readAllStandardError();
    const bool success = exitStatus == QProcess::NormalExit && exitCode == 0;

    QString message;
    if (success) {
        message = decoded(output);
        if (message.isEmpty())
            message = tr("Команда выполнена.");
    } else {
        message = decoded(errors);
        if (message.isEmpty())
            message = decoded(output);
        if (message.isEmpty())
            message = tr("systemctl завершился с кодом %1.").arg(exitCode);
    }

    emit completed(success, message);
}

void ServiceAction::onProcessError(QProcess::ProcessError error)
{
    if (!m_running || error != QProcess::FailedToStart)
        return;

    fail(tr("Не удалось запустить systemctl: %1").arg(m_process.errorString()));
}

void ServiceAction::onActionTimeout()
{
    fail(tr("Тайм-аут выполнения команды."));
}

void ServiceAction::fail(const QString &message)
{
    if (!m_running)
        return;

    m_running = false;
    m_timeoutTimer.stop();

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(500);
    }

    emit completed(false, message);
}
