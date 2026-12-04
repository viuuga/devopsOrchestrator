#include "databasesession.h"

#include <QSqlError>
#include <QUuid>

namespace {

QString nextConnectionName()
{
    // UUID уже уникален; счётчик не нужен и был бы гонкой между потоками.
    return QStringLiteral("devops_orchestrator_db_")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace

DatabaseSession::DatabaseSession() = default;

DatabaseSession::~DatabaseSession()
{
    close();
}

bool DatabaseSession::open(const QString &host, int port, const QString &databaseName,
                           const QString &user, const QString &password,
                           int connectTimeoutMs)
{
    close();
    m_lastError.clear();

    if (!isDriverAvailable()) {
        m_lastError = QStringLiteral(
            "Драйвер QPSQL не найден. Установите плагин Qt PostgreSQL "
            "и системную библиотеку libpq.");
        return false;
    }

    m_connectionName = nextConnectionName();
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QPSQL"), m_connectionName);
    m_database.setHostName(host);
    m_database.setPort(port);
    m_database.setDatabaseName(databaseName);
    m_database.setUserName(user);
    if (!password.isEmpty())
        m_database.setPassword(password);

    const int timeout = connectTimeoutMs > 0 ? connectTimeoutMs : 3000;
    m_database.setConnectOptions(QStringLiteral("connect_timeout=%1").arg(timeout));

    if (!m_database.open()) {
        m_lastError = m_database.lastError().text();
        if (m_lastError.isEmpty())
            m_lastError = QStringLiteral("Не удалось подключиться к PostgreSQL.");
        close();
        return false;
    }

    m_open = true;
    return true;
}

void DatabaseSession::close()
{
    // isValid() == false и при неудачной загрузке драйвера, но объект
    // QSqlDatabase всё равно держит ссылку на соединение. Сбрасываем его
    // всегда, иначе removeDatabase() выдаст "connection is still in use".
    if (m_database.isValid())
        m_database.close();

    m_database = QSqlDatabase();

    if (!m_connectionName.isEmpty()) {
        QSqlDatabase::removeDatabase(m_connectionName);
        m_connectionName.clear();
    }

    m_open = false;
}

bool DatabaseSession::isOpen() const
{
    return m_open;
}

QSqlDatabase &DatabaseSession::database()
{
    return m_database;
}

const QSqlDatabase &DatabaseSession::database() const
{
    return m_database;
}

QString DatabaseSession::lastError() const
{
    return m_lastError;
}

bool DatabaseSession::isDriverAvailable()
{
    return QSqlDatabase::isDriverAvailable(QStringLiteral("QPSQL"));
}
