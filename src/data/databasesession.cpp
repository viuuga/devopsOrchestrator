#include "databasesession.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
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

bool DatabaseSession::open(const QString &databasePath, int busyTimeoutMs)
{
    close();
    m_lastError.clear();

    if (!isDriverAvailable()) {
        m_lastError = QStringLiteral(
            "Драйвер QSQLITE не найден. Установите плагин Qt SQLite.");
        return false;
    }

    if (databasePath.isEmpty()) {
        m_lastError = QStringLiteral("Не указан путь к файлу БД SQLite.");
        return false;
    }

    if (databasePath != QStringLiteral(":memory:")) {
        const QFileInfo info(databasePath);
        if (!info.dir().mkpath(QStringLiteral("."))) {
            m_lastError = QStringLiteral("Не удалось создать каталог для БД: %1")
                              .arg(info.dir().absolutePath());
            return false;
        }
    }

    m_connectionName = nextConnectionName();
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(databasePath);

    const int timeout = busyTimeoutMs > 0 ? busyTimeoutMs : 5000;
    m_database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=%1").arg(timeout));

    if (!m_database.open()) {
        m_lastError = m_database.lastError().text();
        if (m_lastError.isEmpty())
            m_lastError = QStringLiteral("Не удалось открыть базу данных SQLite.");
        close();
        return false;
    }

    {
        QSqlQuery pragmaQuery(m_database);
        if (!pragmaQuery.exec(QStringLiteral("PRAGMA foreign_keys = ON;"))) {
            m_lastError = pragmaQuery.lastError().text();
            pragmaQuery.finish();
            pragmaQuery = QSqlQuery();
            close();
            return false;
        }

        // WAL улучшает параллельное чтение из UI-потока и запись из фонового потока.
        pragmaQuery.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));
        pragmaQuery.exec(QStringLiteral("PRAGMA synchronous = NORMAL;"));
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
    return QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"));
}
