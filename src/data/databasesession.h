#pragma once

#include <QSqlDatabase>
#include <QString>

// Одно именованное подключение к PostgreSQL через драйвер QPSQL.
//
// Важное правило: сессия должна открываться и использоваться только в том
// потоке, в котором был вызван open(). Соединение не разделяется между
// экземплярами: интерфейс и фоновый поток имеют свои независимые сессии.
class DatabaseSession {
public:
    DatabaseSession();
    ~DatabaseSession();

    bool open(const QString &host, int port, const QString &databaseName,
              const QString &user, const QString &password,
              int connectTimeoutMs);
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
