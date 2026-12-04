#pragma once

#include <QSqlDatabase>
#include <QString>

// RAII-обёртка над транзакцией QSqlDatabase.
//
// Гарантирует откат, если commit() не был вызван: любой ранний return из
// метода с несколькими SQL-запросами больше не оставляет открытую транзакцию.
class DatabaseTransaction {
public:
    explicit DatabaseTransaction(QSqlDatabase &database);
    ~DatabaseTransaction();

    DatabaseTransaction(const DatabaseTransaction &) = delete;
    DatabaseTransaction &operator=(const DatabaseTransaction &) = delete;

    bool begin();
    bool commit();
    void rollback();

    bool isActive() const;
    QString lastError() const;

private:
    QSqlDatabase &m_database;
    QString m_error;
    bool m_active = false;
};
