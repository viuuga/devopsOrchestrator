#include "databasetransaction.h"

#include <QSqlError>

DatabaseTransaction::DatabaseTransaction(QSqlDatabase &database)
    : m_database(database)
{
}

DatabaseTransaction::~DatabaseTransaction()
{
    if (m_active)
        m_database.rollback();
}

bool DatabaseTransaction::begin()
{
    if (m_active)
        return true;

    if (!m_database.transaction()) {
        m_error = m_database.lastError().text();
        return false;
    }

    m_active = true;
    m_error.clear();
    return true;
}

bool DatabaseTransaction::commit()
{
    if (!m_active)
        return true;

    if (!m_database.commit()) {
        m_error = m_database.lastError().text();
        m_database.rollback();
        m_active = false;
        return false;
    }

    m_active = false;
    return true;
}

void DatabaseTransaction::rollback()
{
    if (!m_active)
        return;

    m_database.rollback();
    m_active = false;
}

bool DatabaseTransaction::isActive() const
{
    return m_active;
}

QString DatabaseTransaction::lastError() const
{
    return m_error;
}
