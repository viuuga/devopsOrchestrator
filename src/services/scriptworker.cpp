#include "scriptworker.h"

#include <QProcess>

#include "commandrunner.h"

ScriptWorker::ScriptWorker(int timeoutMs, QObject *parent)
    : QObject(parent)
    , m_timeoutMs(timeoutMs)
{
}

void ScriptWorker::runScript(const QString &filePath,
                             const QString &workingDirectory)
{
    if (!CommandRunner::credentialsReady()) {
        emit finished(filePath, -1, QString(),
                      tr("Требуется пароль sudo."));
        return;
    }

    QProcess process;

    if (!workingDirectory.isEmpty())
        process.setWorkingDirectory(workingDirectory);

    CommandRunner::start(process, QStringLiteral("bash"), QStringList() << filePath);

    if (!process.waitForStarted(10000)) {
        emit finished(filePath, -1, QString(),
                      tr("Не удалось запустить bash: %1").arg(process.errorString()));
        return;
    }

    if (!process.waitForFinished(m_timeoutMs)) {
        process.kill();
        process.waitForFinished(5000);

        const QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
        emit finished(filePath, -1, output,
                      tr("Превышено время выполнения скрипта (%1 с).")
                          .arg(m_timeoutMs / 1000));
        return;
    }

    const QString output = QString::fromLocal8Bit(process.readAllStandardOutput());
    QString error = QString::fromLocal8Bit(process.readAllStandardError());

    int exitCode = process.exitCode();
    if (process.exitStatus() != QProcess::NormalExit) {
        exitCode = -1;
        if (error.isEmpty())
            error = tr("Процесс был прерван аварийно.");
    }

    emit finished(filePath, exitCode, output, error);
}
