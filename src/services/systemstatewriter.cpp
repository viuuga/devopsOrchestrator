#include "systemstatewriter.h"

#include "data/dbworker.h"

namespace {

constexpr int defaultRetryIntervalMs = 30000;

} // namespace

SystemStateWriter::SystemStateWriter(const AppConfig &config, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_writer(this)
{
}

SystemStateWriter::~SystemStateWriter()
{
    close();
}

bool SystemStateWriter::initialize()
{
    if (isAvailable())
        return true;

    return ensureConnected();
}

bool SystemStateWriter::write(const QVector<ServiceState> &services)
{
    if (!ensureConnected())
        return false;

    if (!m_writer.syncServices(services)) {
        updateStatus(false, m_writer.lastError(), QString());
        m_writer.close();
        m_retryTimer.restart();
        return false;
    }

    updateStatus(true, QString(), m_writer.warningString());
    return true;
}

bool SystemStateWriter::isAvailable() const
{
    return m_available && m_writer.isOpen();
}

QString SystemStateWriter::errorString() const
{
    return m_error;
}

QString SystemStateWriter::warningString() const
{
    return m_warning;
}

void SystemStateWriter::close()
{
    m_writer.close();
    m_available = false;
}

bool SystemStateWriter::ensureConnected()
{
    if (isAvailable())
        return true;

    const int retryInterval = m_config.database.retryIntervalMs > 0
                                  ? m_config.database.retryIntervalMs
                                  : defaultRetryIntervalMs;

    if (m_retryTimer.isValid() && m_retryTimer.elapsed() < retryInterval)
        return false;

    m_retryTimer.restart();
    m_writer.close();
    m_warning.clear();

    const bool opened = m_writer.open(m_config.database.host,
                                      m_config.database.port,
                                      m_config.database.name,
                                      m_config.database.user,
                                      m_config.database.password,
                                      m_config.database.connectTimeoutMs);
    if (!opened) {
        updateStatus(false, m_writer.lastError(), QString());
        return false;
    }

    // Писатель готовит схему (autoMigrate = true): создаёт недостающие
    // таблицы и генераторы ключей.
    if (!m_writer.prepareSchema(true)) {
        updateStatus(false, m_writer.lastError(), QString());
        m_writer.close();
        return false;
    }

    m_warning = m_writer.warningString();
    updateStatus(true, QString(), m_warning);
    return true;
}

void SystemStateWriter::updateStatus(bool available, const QString &error,
                                     const QString &warning)
{
    m_available = available;
    m_error = error;
    m_warning = warning;
    emitStatusIfChanged();
}

void SystemStateWriter::emitStatusIfChanged()
{
    if (m_statusKnown
        && m_lastAvailable == m_available
        && m_lastError == m_error
        && m_lastWarning == m_warning) {
        return;
    }

    m_statusKnown = true;
    m_lastAvailable = m_available;
    m_lastError = m_error;
    m_lastWarning = m_warning;
    emit statusChanged(m_available, m_error, m_warning);
}
