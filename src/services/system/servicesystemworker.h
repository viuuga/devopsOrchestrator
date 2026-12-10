#pragma once

#include <QObject>
#include <QQueue>
#include <QString>
#include <QTimer>
#include <QVector>

#include "config/appconfig.h"
#include "services/system/servicestate.h"

class ServiceAction;
class ServicePoller;
class SystemStateWriter;

// Координатор фонового потока. Единственный компонент, который:
//   * обращается к systemd (через ServicePoller / ServiceAction);
//   * поручает запись состояния в PostgreSQL SystemStateWriter;
//   * сообщает об обновлении только после успешной записи в БД.
//
// Интерфейс не создаёт systemctl-процессы и не пишет в БД напрямую.
class ServiceSystemWorker : public QObject
{
    Q_OBJECT

public:
    explicit ServiceSystemWorker(const AppConfig &config, QObject *parent = nullptr);
    ~ServiceSystemWorker() override;

public slots:
    void initialize();
    void requestRefresh();
    void requestAction(const QString &unitName, const QString &action);
    void shutdown();

signals:
    // Испускается только после успешной записи состояния в БД.
    void databaseUpdated();
    void databaseStatusChanged(bool available, const QString &error,
                               const QString &warning);
    void refreshingChanged(bool refreshing);
    void actionStateChanged(bool busy, const QString &currentAction);
    void actionFinished(const QString &unitName, const QString &action,
                        bool success, const QString &message);
    void errorOccurred(const QString &message);

private slots:
    void onPollCompleted(QVector<ServiceState> entries, bool success, QString error);
    void onActionCompleted(bool success, QString message);
    void startNextAction();

private:
    struct ActionRequest {
        QString unitName;
        QString action;
    };

    void startPoll();
    void completePendingAction(bool databaseWritten,
                               const QString &failureReason = QString());
    void updateActionState();
    void reportError(const QString &message);

    AppConfig m_config;

    SystemStateWriter *m_writer = nullptr;
    ServicePoller *m_poller = nullptr;
    ServiceAction *m_actionRunner = nullptr;

    QTimer *m_pollTimer = nullptr;
    int m_pollIntervalMs = 10000;

    QQueue<ActionRequest> m_actionQueue;
    ActionRequest m_currentAction;
    bool m_actionRunning = false;
    bool m_hasPendingAction = false;
    bool m_pendingActionSuccess = false;
    QString m_pendingActionMessage;

    bool m_polling = false;
    bool m_pollRequested = false;
    QString m_lastError;
};
