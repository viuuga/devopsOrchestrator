#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

// Выполняет одно действие systemctl <action> <юнит> в фоновом потоке.
class ServiceAction : public QObject
{
    Q_OBJECT

public:
    explicit ServiceAction(QObject *parent = nullptr);

    // Запускает действие. Результат приходит в completed.
    Q_INVOKABLE void run(const QString &action, const QString &unitName);

    // Немедленно останавливает текущую команду (используется при завершении).
    void stop();

signals:
    void completed(bool success, QString message);

private:
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(QProcess::ProcessError error);
    void onActionTimeout();
    void fail(const QString &message);

    QProcess m_process;
    QTimer m_timeoutTimer;
    bool m_running = false;
};
