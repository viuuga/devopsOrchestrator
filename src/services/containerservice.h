#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QThread>
#include <QVariantList>

#include "config/appconfig.h"
#include "data/containerinfo.h"
#include "data/dbworker.h"

class ContainerWorker;

// Фасад управления контейнерами Docker / Podman для QML.
//
// Весь SQL — через dbWorker (dbworker.cpp). Опрашивание docker/podman и
// запуск действий — через ContainerWorker в отдельном потоке (QProcess
// только там). Интерфейс читает контейнеры только из PostgreSQL.
class ContainerService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList containers READ containers NOTIFY containersChanged)
    // Все группы bash-скриптов (SCRIPT_GROUP) для привязки к контейнерам.
    Q_PROPERTY(QVariantList scriptGroups READ scriptGroups NOTIFY scriptGroupsChanged)
    Q_PROPERTY(bool dockerAvailable READ dockerAvailable NOTIFY enginesChanged)
    Q_PROPERTY(bool podmanAvailable READ podmanAvailable NOTIFY enginesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool databaseAvailable READ databaseAvailable NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseError READ databaseError NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseName READ databaseName NOTIFY databaseChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit ContainerService(QObject *parent = nullptr);
    ~ContainerService() override;

    QVariantList containers() const;
    QVariantList scriptGroups() const;

    bool dockerAvailable() const;
    bool podmanAvailable() const;

    bool busy() const;
    bool databaseAvailable() const;
    QString databaseError() const;
    QString databaseName() const;
    QString lastError() const;

    // Опрос контейнеров через docker/podman, запись в БД и обновление UI.
    Q_INVOKABLE void refresh();

    // Действие над контейнером (start / stop / restart / rm).
    Q_INVOKABLE void containerAction(const QString &id,
                                     const QString &action);

    // Привязать / отвязать группу bash-скриптов (SCRIPT_GROUP) к контейнеру.
    Q_INVOKABLE void attachScriptGroup(const QString &containerId, int groupId);
    Q_INVOKABLE void detachScriptGroup(const QString &containerId, int groupId);
    // Группы, привязанные к конкретному контейнеру.
    Q_INVOKABLE QVariantList attachedScriptGroups(const QString &containerId) const;

signals:
    void containersChanged();
    void scriptGroupsChanged();
    void enginesChanged();
    void busyChanged();
    void databaseChanged();
    void lastErrorChanged();

    // В фоновый поток.
    void pollRequested();
    void containerActionRequested(const QString &engine,
                                  const QString &action,
                                  const QString &identifier);

private slots:
    void onContainersPolled(QVector<ContainerInfo> containers,
                            bool dockerAvailable, bool podmanAvailable);
    void onContainerActionFinished(bool success, const QString &message);
    void onWorkerError(const QString &message);

private:
    bool ensureConnected();
    void closeConnection();
    void updateDatabaseState();
    void setLastError(const QString &error);
    void setBusy(bool busy);
    void rebuildContainers(const QVector<ContainerInfo> &containers);
    void reloadScriptGroups();

    AppConfig m_config;
    dbWorker m_db;

    QThread m_workerThread;
    ContainerWorker *m_worker = nullptr;
    QElapsedTimer m_retryTimer;

    QVariantList m_containers;
    bool m_dockerAvailable = false;
    bool m_podmanAvailable = false;
    bool m_busy = false;
    QVariantList m_scriptGroups;
    bool m_databaseKnown = false;
    bool m_lastDatabaseAvailable = false;
    QString m_lastDatabaseError;
    QString m_lastError;
};
