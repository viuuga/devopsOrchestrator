#include "services/process/commandrunner.h"

#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QStandardPaths>

namespace {

bool environmentFlag(const char *name, bool fallback)
{
    const QString value = QString::fromLocal8Bit(qgetenv(name)).trimmed().toLower();
    if (value.isEmpty())
        return fallback;
    return value != QLatin1String("0")
           && value != QLatin1String("false")
           && value != QLatin1String("no")
           && value != QLatin1String("off");
}

QString environmentString(const char *name, const QString &fallback)
{
    const QString value = QString::fromLocal8Bit(qgetenv(name)).trimmed();
    return value.isEmpty() ? fallback : value;
}

QMutex passwordMutex;
QString sessionPassword;

QString passwordSnapshot()
{
    QMutexLocker locker(&passwordMutex);
    return sessionPassword;
}

QStringList passwordFlags()
{
    // -k игнорирует кэш sudo, -S читает пароль из stdin, -p "" убирает
    // приглашение из stderr. Так пароль не попадает в аргументы.
    return {QStringLiteral("-k"), QStringLiteral("-S"),
            QStringLiteral("-p"), QString()};
}

void writePassword(QProcess &process, const QString &password)
{
    QByteArray data = password.toUtf8();
    process.write(data);
    process.write(QByteArrayLiteral("\n"));
    data.fill('\0');
    process.closeWriteChannel();
}

} // namespace

bool CommandRunner::useSudo()
{
    return environmentFlag("DEVOPS_USE_SUDO", true);
}

QString CommandRunner::sudoExecutable()
{
    const QString configured = environmentString("DEVOPS_SUDO_EXECUTABLE", QString());
    if (!configured.isEmpty())
        return configured;

    const QString found = QStandardPaths::findExecutable(QStringLiteral("sudo"));
    return found.isEmpty() ? QStringLiteral("sudo") : found;
}

QStringList CommandRunner::sudoFlags()
{
    // По умолчанию non-interactive: в фоновых потоках нельзя вводить пароль.
    const QString configured = environmentString("DEVOPS_SUDO_FLAGS", QStringLiteral("-n"));
    if (configured.isEmpty())
        return {};

    const QStringList flags = configured.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return flags;
}

bool CommandRunner::hasPassword()
{
    QMutexLocker locker(&passwordMutex);
    return !sessionPassword.isEmpty();
}

void CommandRunner::setPassword(const QString &password)
{
    QMutexLocker locker(&passwordMutex);
    sessionPassword = password;
}

void CommandRunner::clearPassword()
{
    QMutexLocker locker(&passwordMutex);
    sessionPassword.fill(QChar('\0'));
    sessionPassword.clear();
}

bool CommandRunner::credentialsReady()
{
    return !useSudo() || hasPassword();
}

bool CommandRunner::applySudo(QString &program, QStringList &arguments,
                              bool *passwordMode)
{
    if (passwordMode)
        *passwordMode = false;

    if (!useSudo())
        return false;

    // Не оборачивать уже обёрнутые команды и сам sudo.
    const QString baseName = program.section(QLatin1Char('/'), -1);
    if (baseName == QLatin1String("sudo"))
        return false;

    QStringList wrapped;
    if (hasPassword()) {
        wrapped = passwordFlags();
        if (passwordMode)
            *passwordMode = true;
    } else {
        wrapped = sudoFlags();
    }

    wrapped.append(program);
    wrapped.append(arguments);

    program = sudoExecutable();
    arguments = wrapped;
    return true;
}

void CommandRunner::start(QProcess &process,
                          const QString &program,
                          const QStringList &arguments)
{
    QString wrappedProgram = program;
    QStringList wrappedArguments = arguments;

    bool passwordMode = false;
    const bool wrapped = applySudo(wrappedProgram, wrappedArguments, &passwordMode);
    const QString password = passwordMode ? passwordSnapshot() : QString();

    process.start(wrappedProgram, wrappedArguments);

    if (wrapped && passwordMode && !password.isEmpty())
        writePassword(process, password);
}

void CommandRunner::startSudoValidation(QProcess &process,
                                        const QString &password)
{
    QStringList arguments = passwordFlags();
    arguments.append(QStringLiteral("-v"));
    process.start(sudoExecutable(), arguments);
    writePassword(process, password);
}
