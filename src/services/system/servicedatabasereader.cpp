#include "services/system/servicedatabasereader.h"

#include "data/dbworker.h"

namespace {

constexpr int defaultRetryIntervalMs = 30000;

} // namespace

ServiceDatabaseReader::ServiceDatabaseReader(const AppConfig &config, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_database(this)
{
}

ServiceDatabaseReader::~ServiceDatabaseReader()
{
    close();
}

bool ServiceDatabaseReader::reload(QVector<ServiceState> &services)
{
    services.clear();
    m_error.clear();
    m_warning.clear();

    if (!ensureConnected())
        return false;

    services = m_database.loadServices();
    m_error = m_database.lastError();
    m_warning = m_database.warningString();

    if (!m_database.isOpen() || !m_error.isEmpty()) {
        closeConnection();
        return false;
    }
    return true;
}

QVariantList ServiceDatabaseReader::historyForService(const QString &unitName, int limit)
{
    if (!ensureConnected())
        return {};

    QVariantList history = m_database.loadHistory(unitName, limit);
    if (!m_database.isOpen() || !m_database.lastError().isEmpty()) {
        closeConnection();
        return {};
    }
    return history;
}

QVariantList ServiceDatabaseReader::loadServiceGroups()
{
    if (!ensureConnected())
        return {};

    QVariantList groups = m_database.loadServiceGroups();
    if (!m_database.isOpen() || !m_database.lastError().isEmpty()) {
        closeConnection();
        return {};
    }
    return groups;
}

int ServiceDatabaseReader::createServiceGroup(const QString &name,
                                              const QString &description)
{
    if (!ensureConnected())
        return -1;

    const int id = m_database.createServiceGroup(name, description);
    if (!m_database.isOpen())
        closeConnection();
    return id;
}

bool ServiceDatabaseReader::removeServiceGroup(int groupId)
{
    if (!ensureConnected())
        return false;

    const bool ok = m_database.removeServiceGroup(groupId);
    if (!m_database.isOpen())
        closeConnection();
    return ok;
}

bool ServiceDatabaseReader::addServiceToGroup(int groupId, const QString &unitName)
{
    if (!ensureConnected())
        return false;

    const bool ok = m_database.addServiceToGroup(groupId, unitName);
    if (!m_database.isOpen())
        closeConnection();
    return ok;
}

bool ServiceDatabaseReader::removeServiceFromGroup(int groupId,
                                                   const QString &unitName)
{
    if (!ensureConnected())
        return false;

    const bool ok = m_database.removeServiceFromGroup(groupId, unitName);
    if (!m_database.isOpen())
        closeConnection();
    return ok;
}

QStringList ServiceDatabaseReader::loadServiceGroupMembers(int groupId)
{
    if (!ensureConnected())
        return {};

    const QStringList members = m_database.loadServiceGroupMembers(groupId);
    if (!m_database.isOpen())
        closeConnection();
    return members;
}

QVariantList ServiceDatabaseReader::loadGroupsForService(const QString &unitName)
{
    if (!ensureConnected())
        return {};

    const QVariantList groups = m_database.loadGroupsForService(unitName);
    if (!m_database.isOpen())
        closeConnection();
    return groups;
}

bool ServiceDatabaseReader::isAvailable() const
{
    return m_database.isOpen();
}

QString ServiceDatabaseReader::databaseName() const
{
    return m_database.databaseName();
}

QString ServiceDatabaseReader::errorString() const
{
    return m_database.lastError();
}

QString ServiceDatabaseReader::warningString() const
{
    return m_database.warningString();
}

void ServiceDatabaseReader::resetRetry()
{
    m_retryTimer.invalidate();
}

void ServiceDatabaseReader::close()
{
    m_database.close();
}

bool ServiceDatabaseReader::ensureConnected()
{
    if (m_database.isOpen())
        return true;

    const int retryInterval = m_config.database.retryIntervalMs > 0
                                  ? m_config.database.retryIntervalMs
                                  : defaultRetryIntervalMs;
    if (m_retryTimer.isValid() && m_retryTimer.elapsed() < retryInterval)
        return false;

    m_retryTimer.restart();
    closeConnection();

    const bool opened = m_database.open(m_config.database.path,
                                        m_config.database.busyTimeoutMs);
    if (!opened) {
        m_error = m_database.lastError();
        m_warning.clear();
        return false;
    }

    if (!m_database.verifySchema()) {
        m_error = m_database.lastError();
        m_warning.clear();
        closeConnection();
        return false;
    }

    m_error.clear();
    m_warning.clear();
    return true;
}

void ServiceDatabaseReader::closeConnection()
{
    m_database.close();
}
