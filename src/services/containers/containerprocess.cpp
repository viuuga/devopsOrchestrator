#include "services/containers/containerprocess.h"

#include <QProcess>

#include "services/process/commandrunner.h"

bool ContainerProcess::runSync(const QString &program,
                               const QStringList &arguments,
                               int timeoutMs,
                               QByteArray *stdOut,
                               QByteArray *stdErr)
{
    QProcess process;
    CommandRunner::start(process, program, arguments);

    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        return false;
    }

    if (stdOut)
        *stdOut = process.readAllStandardOutput();
    if (stdErr)
        *stdErr = process.readAllStandardError();

    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

bool ContainerProcess::commandSucceeds(const QString &program,
                                       const QStringList &arguments,
                                       int timeoutMs)
{
    return runSync(program, arguments, timeoutMs);
}

QString ContainerProcess::decoded(const QByteArray &data)
{
    return QString::fromLocal8Bit(data).trimmed();
}

bool ContainerProcess::isSupportedEngine(const QString &engine)
{
    return engine == QStringLiteral("docker") || engine == QStringLiteral("podman");
}
