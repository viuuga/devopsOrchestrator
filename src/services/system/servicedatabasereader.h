#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>

#include <memory>

#include "config/appconfig.h"
#include "data/dbworker.h"
#include "services/system/servicestate.h"

// Read-only подключение интерфейса к PostgreSQL.
//
// Весь SQL выполняется через dbWorker. Этот класс только управляет циклом
// переподключения, таймером обновления и отдаёт данные строго из базы —
// без кэша в памяти и без fallback.
class ServiceDatabaseReader : public QObject
{
    Q_OBJECT

public:
    explicit ServiceDatabaseReader(const AppConfig &config, QObject *parent = nullptr);
    ~ServiceDatabaseReader() override;

    bool reload(QVector<ServiceState> &services);
    QVariantList historyForService(const QString &unitName, int limit);

    QVariantList loadServiceGroups();
    int createServiceGroup(const QString &name, const QString &description);
    bool removeServiceGroup(int groupId);
    bool addServiceToGroup(int groupId, const QString &unitName);
    bool removeServiceFromGroup(int groupId, const QString &unitName);
    QStringList loadServiceGroupMembers(int groupId);
    QVariantList loadGroupsForService(const QString &unitName);

    bool isAvailable() const;
    QString databaseName() const;
    QString errorString() const;
    QString warningString() const;

    // Сбросить паузу перед следующей попыткой подключения.
    void resetRetry();
    void close();

private:
    bool ensureConnected();
    void closeConnection();

    AppConfig m_config;
    dbWorker m_database;
    QElapsedTimer m_retryTimer;
    QString m_error;
    QString m_warning;
};
