#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "config/appconfig.h"
#include "services/system/servicelistcontroller.h"

class ServiceDatabaseReader;
class ServiceSystemWorker;

// Тонкий UI-фасад. Не обращается к systemd и не запускает процессы:
//   * чтение списка служб и истории — через ServiceDatabaseReader;
//   * модель, поиск, фильтр и счётчики — через ServiceListController;
//   * действия — через ServiceSystemWorker в отдельном потоке.
//
// Интерфейс обновляется только после того, как фоновый поток записал
// состояние в БД. Все публичные Q_PROPERTY остаются прежними, чтобы QML
// не зависел от внутреннего разбиения классов.
class ServiceManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QAbstractItemModel *services READ services CONSTANT)
    Q_PROPERTY(QVariantList serviceGroups READ serviceGroups NOTIFY serviceGroupsChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool refreshing READ refreshing NOTIFY refreshingChanged)
    Q_PROPERTY(bool databaseAvailable READ databaseAvailable NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseError READ databaseError NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseWarning READ databaseWarning NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseName READ databaseName NOTIFY databaseChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(int serviceCount READ serviceCount NOTIFY countersChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY countersChanged)
    Q_PROPERTY(int failedCount READ failedCount NOTIFY countersChanged)
    Q_PROPERTY(QString actionInProgress READ actionInProgress NOTIFY busyChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(QString stateFilter READ stateFilter WRITE setStateFilter NOTIFY stateFilterChanged)

public:
    explicit ServiceManager(QObject *parent = nullptr);
    ~ServiceManager() override;

    QAbstractItemModel *services();
    bool busy() const;
    bool refreshing() const;
    bool databaseAvailable() const;
    QString databaseError() const;
    QString databaseWarning() const;
    QString databaseName() const;
    QString lastError() const;
    int serviceCount() const;
    int activeCount() const;
    int failedCount() const;
    QString actionInProgress() const;

    QString searchText() const;
    void setSearchText(const QString &text);

    QString stateFilter() const;
    void setStateFilter(const QString &filter);

    // Немедленный внеплановый опрос системы. Интерфейс обновится только
    // после того, как фоновый поток сохранит результат в БД.
    Q_INVOKABLE void refresh();

    // Единая точка входа для QML: действие проверяется и уходит в очередь
    // фонового потока. Отдельные методы оставлены для читаемости C++-кода.
    Q_INVOKABLE void performAction(const QString &unitName, const QString &action);

    Q_INVOKABLE void startService(const QString &unitName);
    Q_INVOKABLE void stopService(const QString &unitName);
    Q_INVOKABLE void restartService(const QString &unitName);
    Q_INVOKABLE void reloadService(const QString &unitName);
    Q_INVOKABLE void enableService(const QString &unitName);
    Q_INVOKABLE void disableService(const QString &unitName);

    Q_INVOKABLE QVariantList historyForService(const QString &unitName);
    Q_INVOKABLE QVariantMap serviceInfo(const QString &unitName) const;

    // -------- Группы служб --------
    QVariantList serviceGroups() const;
    Q_INVOKABLE void reloadServiceGroups();
    Q_INVOKABLE int createServiceGroup(const QString &name,
                                       const QString &description = QString());
    Q_INVOKABLE bool removeServiceGroup(int groupId);
    Q_INVOKABLE bool addServiceToGroup(int groupId, const QString &unitName);
    Q_INVOKABLE bool removeServiceFromGroup(int groupId, const QString &unitName);
    Q_INVOKABLE QVariantList groupsForService(const QString &unitName);
    Q_INVOKABLE void performGroupAction(int groupId, const QString &action);

signals:
    void busyChanged();
    void refreshingChanged();
    void databaseChanged();
    void lastErrorChanged();
    void countersChanged();
    void searchTextChanged();
    void stateFilterChanged();
    void servicesUpdated();
    void serviceGroupsChanged();
    void actionFinished(const QString &unitName, const QString &action,
                        bool success, const QString &message);

    // В фоновый поток.
    void refreshRequested();
    void actionRequested(const QString &unitName, const QString &action);

private slots:
    void reloadFromDatabase();
    void onDatabaseUpdated();
    void onWorkerDatabaseStatus(bool available, const QString &error,
                                const QString &warning);
    void onWorkerActionState(bool busy, const QString &currentAction);
    void onWorkerRefreshingChanged(bool refreshing);
    void onWorkerError(const QString &message);

private:
    void enqueueAction(const QString &unitName, const QString &action);
    void updateDatabaseState();
    void setLastError(const QString &error);
    bool isKnownUnit(const QString &unitName) const;
    static bool isSupportedAction(const QString &action);

    ServiceListController m_list;
    AppConfig m_config;

    ServiceDatabaseReader *m_database = nullptr;

    QThread m_workerThread;
    ServiceSystemWorker *m_worker = nullptr;

    QTimer m_dbRefreshTimer;
    int m_historyLimit = 100;

    bool m_busy = false;
    bool m_refreshing = false;
    bool m_databaseAvailabilityKnown = false;
    bool m_lastDatabaseAvailable = false;

    QString m_workerError;
    QString m_workerWarning;
    QString m_databaseError;
    QString m_databaseWarning;

    QString m_actionInProgress;
    QString m_lastError;
    QVariantList m_serviceGroups;
};
