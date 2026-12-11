#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

// Запуск одного bash-скрипта в отдельном потоке.
//
// QProcess создаётся здесь, внутри рабочего потока: ни интерфейсный поток,
// ни поток ServiceSystemWorker этот объект не используют. Рабочий каталог
// процесса берётся из группы скрипта (или каталога скриптов по умолчанию).
//
// Потоковый вывод: stdout/stderr отдаются по мере поступления через
// outputReceived() (реальное время для UI), а finished() повторяет полный
// буфер для совместимости.
class ScriptWorker : public QObject
{
    Q_OBJECT

public:
    explicit ScriptWorker(int timeoutMs, QObject *parent = nullptr);

    // Асинхронно: завершается сигналом finished().
    Q_INVOKABLE void runScript(const QString &filePath,
                               const QString &workingDirectory,
                               const QStringList &arguments = {});

    // Остановить текущий запуск (kill), если он идёт.
    Q_INVOKABLE void stopScript();

signals:
    // stream: "stdout" / "stderr".
    void outputReceived(const QString &filePath, const QString &stream,
                        const QString &chunk);
    void finished(const QString &filePath, int exitCode,
                  const QString &output, const QString &error);

private slots:
    void onReadyReadStandardOutput();
    void onReadyReadStandardError();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onTimeout();

private:
    void appendOutput(const QByteArray &data, QByteArray &buffer,
                      const QString &stream);
    void emitFinished(int exitCode, const QString &error);

    int m_timeoutMs;
    QProcess m_process;
    QTimer m_timeoutTimer;
    QString m_filePath;
    QByteArray m_output;
    QByteArray m_error;
    bool m_running = false;
    bool m_killedByTimeout = false;
    bool m_stoppedByUser = false;
};
