#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QVector>

#include <memory>

#include "config/appconfig.h"
#include "data/dbworker.h"
#include "services/system/servicestate.h"

// Запись состояния служб в PostgreSQL из фонового потока.
//
// Владеет dbWorker (своя сессия в этом потоке), миграцией и записью состояния.
// ServiceSystemWorker только координирует опрос systemd и очередь действий —
// он не трогает systemctl из интерфейсного потока и не работает с БД напрямую.
class SystemStateWriter : public QObject
{
    Q_OBJECT

public:
    explicit SystemStateWriter(const AppConfig &config, QObject *parent = nullptr);
    ~SystemStateWriter() override;

    bool initialize();
    bool write(const QVector<ServiceState> &services);

    bool isAvailable() const;
    QString errorString() const;
    QString warningString() const;
    void close();

signals:
    void statusChanged(bool available, const QString &error,
                       const QString &warning);

private:
    bool ensureConnected();
    void updateStatus(bool available, const QString &error,
                      const QString &warning);
    void emitStatusIfChanged();

    AppConfig m_config;
    dbWorker m_writer;
    QElapsedTimer m_retryTimer;
    bool m_available = false;
    QString m_error;
    QString m_warning;

    bool m_statusKnown = false;
    bool m_lastAvailable = false;
    QString m_lastError;
    QString m_lastWarning;
};
