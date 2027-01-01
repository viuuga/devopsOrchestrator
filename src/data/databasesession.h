#pragma once

#include <QSqlDatabase>
#include <QString>

// Одно именованное подключение к локальной БД SQLite через драйвер QSQLITE.
//
// Важное правило: сессия должна открываться и использоваться только в том
// потоке, в котором был вызван open(). Соединение не разделяется между
// экземплярами: интерфейс и фоновый поток имеют свои независимые сессии.
class DatabaseSession {
public:
    DatabaseSession();
    ~DatabaseSession();

    bool open(const QString &databasePath, int busyTimeoutMs = 5000);
    void close();

    bool isOpen() const;
    QSqlDatabase &database();
    const QSqlDatabase &database() const;

    // Ошибка последнего open(). Сохраняется после close(), чтобы вызывающий
    // код мог показать причину сбоя подключения.
    QString lastError() const;

    static bool isDriverAvailable();

private:
    QSqlDatabase m_database;
    QString m_connectionName;
    QString m_lastError;
    bool m_open = false;
};
