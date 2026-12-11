#pragma once

#include <QMap>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <QVector>

#include "services/system/servicestate.h"

// Опрос состояния systemd через systemctl.
//
// Выполняется только в фоновом потоке. Опрос состоит из двух шагов:
//   1. systemctl list-unit-files --type=service  (имя юнита + автозапуск)
//   2. systemctl list-units --type=service --all (статус, описание, PID)
//
// Класс отвечает только за жизненный цикл QProcess; разбор вывода вынесен
// в SystemctlParser.
class ServicePoller : public QObject
{
    Q_OBJECT

public:
    explicit ServicePoller(QObject *parent = nullptr);

    // Запускает опрос. Результат приходит в pollCompleted.
    Q_INVOKABLE void startPoll();

    // Немедленно останавливает текущий опрос (используется при завершении).
    void stop();

signals:
    // Испускается по завершении опроса (успешном или с ошибкой).
    void pollCompleted(QVector<ServiceState> entries, bool success, QString error);
    void refreshingChanged(bool refreshing);

private:
    void startStep(int step);
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(QProcess::ProcessError error);
    void onPollTimeout();
    void failPoll(const QString &message);

    QProcess m_process;
    QTimer m_timeoutTimer;
    bool m_polling = false;
    int m_step = 0;
    QMap<QString, ServiceState> m_entries;
};
