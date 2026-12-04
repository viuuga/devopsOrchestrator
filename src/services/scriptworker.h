#pragma once

#include <QObject>
#include <QString>

// Запуск одного bash-скрипта в отдельном потоке.
//
// QProcess создаётся здесь, внутри рабочего потока: ни интерфейсный поток,
// ни поток ServiceSystemWorker этот объект не используют. Рабочий каталог
// процесса берётся из группы скрипта (или каталога скриптов по умолчанию).
class ScriptWorker : public QObject
{
    Q_OBJECT

public:
    explicit ScriptWorker(int timeoutMs, QObject *parent = nullptr);

    // Асинхронно: завершается сигналом finished().
    Q_INVOKABLE void runScript(const QString &filePath,
                               const QString &workingDirectory);

signals:
    void finished(const QString &filePath, int exitCode,
                  const QString &output, const QString &error);

private:
    int m_timeoutMs;
};
