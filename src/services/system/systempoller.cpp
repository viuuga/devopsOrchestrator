#include "services/system/systempoller.h"

#include <QStringList>

#include "services/process/commandrunner.h"
#include "services/system/systemctl.h"
#include "services/system/systemctlparser.h"

namespace {

constexpr int pollTimeoutMs = 20000;

QString decoded(const QByteArray &data)
{
    return QString::fromLocal8Bit(data).trimmed();
}

} // namespace

ServicePoller::ServicePoller(QObject *parent)
    : QObject(parent)
{
    m_process.setProcessChannelMode(QProcess::SeparateChannels);
    m_timeoutTimer.setSingleShot(true);

    connect(&m_process, &QProcess::finished,
            this, &ServicePoller::onProcessFinished);
    connect(&m_process, &QProcess::errorOccurred, this,
            &ServicePoller::onProcessError);
    connect(&m_timeoutTimer, &QTimer::timeout,
            this, &ServicePoller::onPollTimeout);
}

void ServicePoller::startPoll()
{
    if (m_polling)
        return;

    if (!CommandRunner::credentialsReady()) {
        emit pollCompleted({}, false, tr("Требуется пароль sudo."));
        return;
    }

    if (!Systemctl::isAvailable()) {
        emit pollCompleted({}, false,
                           tr("systemctl не найден. Управление службами доступно "
                              "только в системах с systemd."));
        return;
    }

    m_polling = true;
    m_step = 0;
    m_entries.clear();
    emit refreshingChanged(true);

    startStep(0);
}

void ServicePoller::stop()
{
    if (!m_polling)
        return;

    m_polling = false;
    m_timeoutTimer.stop();

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(500);
    }
}

void ServicePoller::startStep(int step)
{
    const QStringList arguments = step == 0
        ? Systemctl::listUnitFilesArguments()
        : Systemctl::listUnitsArguments();

    CommandRunner::start(m_process, Systemctl::executable(), arguments);
    m_timeoutTimer.start(pollTimeoutMs);
}

void ServicePoller::onProcessFinished(int exitCode,
                                      QProcess::ExitStatus exitStatus)
{
    if (!m_polling)
        return;

    m_timeoutTimer.stop();

    const QByteArray output = m_process.readAllStandardOutput();
    const QByteArray errors = m_process.readAllStandardError();
    const bool success = exitStatus == QProcess::NormalExit && exitCode == 0;

    if (!success) {
        const QString message = decoded(errors);
        failPoll(message.isEmpty()
                     ? tr("systemctl завершился с кодом %1.").arg(exitCode)
                     : message);
        return;
    }

    if (m_step == 0) {
        SystemctlParser::parseUnitFiles(output, m_entries);
        m_step = 1;
        startStep(1);
        return;
    }

    SystemctlParser::parseUnits(output, m_entries);

    QVector<ServiceState> entries;
    entries.reserve(m_entries.size());
    for (auto it = m_entries.constBegin(); it != m_entries.constEnd(); ++it)
        entries.append(it.value());

    m_polling = false;
    emit pollCompleted(entries, true, QString());
    emit refreshingChanged(false);
}

void ServicePoller::onProcessError(QProcess::ProcessError error)
{
    if (!m_polling || error != QProcess::FailedToStart)
        return;

    failPoll(tr("Не удалось запустить systemctl: %1").arg(m_process.errorString()));
}

void ServicePoller::onPollTimeout()
{
    if (!m_polling)
        return;

    failPoll(tr("Тайм-аут при получении списка служб."));
}

void ServicePoller::failPoll(const QString &message)
{
    if (!m_polling)
        return;

    m_polling = false;
    m_timeoutTimer.stop();

    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(500);
    }

    emit pollCompleted({}, false, message);
    emit refreshingChanged(false);
}
