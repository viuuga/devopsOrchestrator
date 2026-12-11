#include "services/scripts/scriptworker.h"

#include "services/process/commandrunner.h"

ScriptWorker::ScriptWorker(int timeoutMs, QObject *parent)
    : QObject(parent)
    , m_timeoutMs(timeoutMs)
    , m_process(this)
    , m_timeoutTimer(this)
{
    m_process.setProcessChannelMode(QProcess::SeparateChannels);

    connect(&m_process, &QProcess::readyReadStandardOutput,
            this, &ScriptWorker::onReadyReadStandardOutput);
    connect(&m_process, &QProcess::readyReadStandardError,
            this, &ScriptWorker::onReadyReadStandardError);
    connect(&m_process, &QProcess::finished,
            this, &ScriptWorker::onProcessFinished);

    m_timeoutTimer.setSingleShot(true);
    connect(&m_timeoutTimer, &QTimer::timeout, this, &ScriptWorker::onTimeout);
}

void ScriptWorker::runScript(const QString &filePath,
                             const QString &workingDirectory,
                             const QStringList &arguments)
{
    if (m_running) {
        // Один запуск за раз: завершить предыдущий.
        stopScript();
    }

    if (!CommandRunner::credentialsReady()) {
        emit finished(filePath, -1, QString(),
                      tr("Требуется пароль sudo."));
        return;
    }

    m_filePath = filePath;
    m_output.clear();
    m_error.clear();
    m_killedByTimeout = false;
    m_stoppedByUser = false;

    if (!workingDirectory.isEmpty())
        m_process.setWorkingDirectory(workingDirectory);

    m_running = true;
    QStringList bashArgs;
    bashArgs << filePath;
    bashArgs.append(arguments);
    CommandRunner::start(m_process, QStringLiteral("bash"), bashArgs);

    if (!m_process.waitForStarted(10000)) {
        m_running = false;
        emit finished(filePath, -1, QString(),
                      tr("Не удалось запустить bash: %1")
                          .arg(m_process.errorString()));
        return;
    }

    // Процесс мог завершиться синхронно до старта таймера.
    if (m_running && m_timeoutMs > 0)
        m_timeoutTimer.start(m_timeoutMs);
}

void ScriptWorker::stopScript()
{
    if (!m_running)
        return;

    m_stoppedByUser = true;
    m_timeoutTimer.stop();
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(5000);
    }
}

void ScriptWorker::onReadyReadStandardOutput()
{
    appendOutput(m_process.readAllStandardOutput(), m_output,
                 QStringLiteral("stdout"));
}

void ScriptWorker::onReadyReadStandardError()
{
    appendOutput(m_process.readAllStandardError(), m_error,
                 QStringLiteral("stderr"));
}

void ScriptWorker::appendOutput(const QByteArray &data, QByteArray &buffer,
                                const QString &stream)
{
    if (data.isEmpty())
        return;
    buffer += data;
    const QString chunk = QString::fromLocal8Bit(data);
    emit outputReceived(m_filePath, stream, chunk);
}

void ScriptWorker::onProcessFinished(int exitCode,
                                     QProcess::ExitStatus exitStatus)
{
    if (!m_running)
        return;

    m_timeoutTimer.stop();

    // Добрать остатки, которые могли не прийти через readyRead.
    appendOutput(m_process.readAllStandardOutput(), m_output,
                 QStringLiteral("stdout"));
    appendOutput(m_process.readAllStandardError(), m_error,
                 QStringLiteral("stderr"));

    QString error;
    int finalExitCode = exitCode;

    if (m_killedByTimeout) {
        finalExitCode = -1;
        error = tr("Превышено время выполнения скрипта (%1 с).")
                    .arg(m_timeoutMs / 1000);
    } else if (m_stoppedByUser) {
        finalExitCode = -1;
        error = tr("Скрипт остановлен пользователем.");
    } else if (exitStatus != QProcess::NormalExit) {
        finalExitCode = -1;
        error = tr("Процесс был прерван аварийно.");
    }

    emitFinished(finalExitCode, error);
}

void ScriptWorker::onTimeout()
{
    if (!m_running)
        return;

    m_killedByTimeout = true;
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(5000);
    }
    // onProcessFinished вызывается после kill; если нет — завершим сами.
    if (m_running)
        emitFinished(-1, tr("Превышено время выполнения скрипта (%1 с).")
                             .arg(m_timeoutMs / 1000));
}

void ScriptWorker::emitFinished(int exitCode, const QString &error)
{
    if (!m_running)
        return;
    m_running = false;
    m_timeoutTimer.stop();

    QString combinedError = QString::fromLocal8Bit(m_error);
    if (!error.isEmpty()) {
        if (!combinedError.isEmpty())
            combinedError += QLatin1Char('\n');
        combinedError += error;
    }

    emit finished(m_filePath, exitCode, QString::fromLocal8Bit(m_output),
                  combinedError);
}
