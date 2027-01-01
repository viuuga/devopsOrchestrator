#include "services/process/sudosession.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThread>

#include "services/process/commandrunner.h"

SudoSession::SudoSession(QObject *parent)
    : QObject(parent)
{
    // Без sudo пароль не нужен: приложение работает от обычного пользователя.
    if (!CommandRunner::useSudo()) {
        m_authenticated = true;
        return;
    }

    const QString saved = loadPasswordFromProfile();
    if (!saved.isEmpty()) {
        m_rememberPassword = true;
        m_autoAuthenticating = true;
        authenticate(saved, true);
    }
}

SudoSession::~SudoSession()
{
    CommandRunner::clearPassword();

    if (m_authThread && m_authThread->isRunning()) {
        if (!m_authThread->wait(25000)) {
            m_authThread->terminate();
            m_authThread->wait(2000);
        }
    }
}

bool SudoSession::required() const
{
    return CommandRunner::useSudo();
}

bool SudoSession::authenticated() const
{
    return m_authenticated;
}

bool SudoSession::busy() const
{
    return m_busy;
}

bool SudoSession::rememberPassword() const
{
    return m_rememberPassword;
}

void SudoSession::authenticate(const QString &password, bool remember)
{
    if (!required()) {
        if (!m_authenticated) {
            m_authenticated = true;
            emit authenticatedChanged();
        }
        return;
    }

    if (m_authenticated || m_busy)
        return;

    if (password.isEmpty()) {
        emit authenticationFailed(tr("Введите пароль sudo."));
        return;
    }

    m_pendingPassword = password;
    m_rememberOnSuccess = remember;
    const quint64 generation = ++m_validationGeneration;
    setBusy(true);

    QString passwordCopy = password;

    // Проверка выполняется в отдельном потоке: QProcess не должен работать
    // в интерфейсном потоке. QThread::create достаточно, потому что процесс
    // здесь синхронный (waitForFinished) и event loop не нужен.
    QThread *thread = QThread::create([this, passwordCopy = std::move(passwordCopy), generation]() mutable {
        QProcess process;
        process.setProcessChannelMode(QProcess::SeparateChannels);
        CommandRunner::startSudoValidation(process, passwordCopy);

        bool success = false;
        QString error;

        if (!process.waitForStarted(5000)) {
            process.kill();
            process.waitForFinished(1000);
            error = SudoSession::tr("Не удалось запустить sudo: %1")
                        .arg(process.errorString());
        } else {
            if (!process.waitForFinished(15000)) {
                process.kill();
                process.waitForFinished(2000);
                error = SudoSession::tr("Проверка пароля sudo не завершилась "
                                        "за отведённое время.");
            } else if (process.exitStatus() == QProcess::NormalExit
                       && process.exitCode() == 0) {
                success = true;
            } else {
                error = QString::fromLocal8Bit(
                            process.readAllStandardError()).trimmed();
                if (error.isEmpty())
                    error = SudoSession::tr("Неверный пароль sudo.");
            }
        }

        passwordCopy.fill(QChar('\0'));
        passwordCopy.clear();

        QMetaObject::invokeMethod(this, "onValidationFinished",
                                  Qt::QueuedConnection,
                                  Q_ARG(bool, success),
                                  Q_ARG(QString, error),
                                  Q_ARG(quint64, generation));
    });

    m_authThread = thread;
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void SudoSession::clear()
{
    if (!required())
        return;

    ++m_validationGeneration;
    m_rememberOnSuccess = false;
    m_autoAuthenticating = false;
    m_pendingPassword.fill(QChar('\0'));
    m_pendingPassword.clear();
    CommandRunner::clearPassword();
    forgetSavedPassword();
    setRememberPassword(false);

    if (m_authenticated) {
        m_authenticated = false;
        emit authenticatedChanged();
    }
}

void SudoSession::onValidationFinished(bool success, const QString &error, quint64 generation)
{
    setBusy(false);

    if (generation != m_validationGeneration || m_pendingPassword.isEmpty())
        return;

    const bool wasAuto = m_autoAuthenticating;
    m_autoAuthenticating = false;

    if (success) {
        CommandRunner::setPassword(m_pendingPassword);
        if (m_rememberOnSuccess) {
            savePasswordToProfile(m_pendingPassword);
            setRememberPassword(true);
        } else {
            forgetSavedPassword();
            setRememberPassword(false);
        }
        m_pendingPassword.fill(QChar('\0'));
        m_pendingPassword.clear();

        if (!m_authenticated) {
            m_authenticated = true;
            emit authenticatedChanged();
        }
        return;
    }

    m_pendingPassword.fill(QChar('\0'));
    m_pendingPassword.clear();
    CommandRunner::clearPassword();

    if (wasAuto) {
        forgetSavedPassword();
        setRememberPassword(false);
    }

    if (m_authenticated) {
        m_authenticated = false;
        emit authenticatedChanged();
    }

    emit authenticationFailed(error.isEmpty() ? tr("Неверный пароль sudo.")
                                               : error);
}

void SudoSession::setBusy(bool busy)
{
    if (m_busy == busy)
        return;

    m_busy = busy;
    emit busyChanged();
}

void SudoSession::setRememberPassword(bool remember)
{
    if (m_rememberPassword == remember)
        return;

    m_rememberPassword = remember;
    emit rememberPasswordChanged();
}

QString SudoSession::savedPasswordFilePath()
{
    const QString configDir =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (configDir.isEmpty())
        return QString();
    return QDir(configDir).filePath(QStringLiteral("sudo_auth.dat"));
}

QByteArray SudoSession::obfuscationKey()
{
    QByteArray seed = QSysInfo::machineUniqueId();
    if (seed.isEmpty())
        seed = QSysInfo::machineHostName().toUtf8();
    seed.append(":DevOpsOrchestrator:sudo-profile-v1");
    return QCryptographicHash::hash(seed, QCryptographicHash::Sha256);
}

bool SudoSession::savePasswordToProfile(const QString &password)
{
    const QString path = savedPasswordFilePath();
    if (path.isEmpty() || password.isEmpty())
        return false;

    const QFileInfo info(path);
    if (!info.dir().mkpath(QStringLiteral(".")))
        return false;

    const QByteArray key = obfuscationKey();
    QByteArray payload = password.toUtf8();
    for (int i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<char>(payload.at(i) ^ key.at(i % key.size()));

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    const QByteArray encoded = payload.toBase64();
    const qint64 written = file.write(encoded);
    file.close();
    return written == encoded.size();
}

QString SudoSession::loadPasswordFromProfile()
{
    const QString path = savedPasswordFilePath();
    if (path.isEmpty())
        return QString();

    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
        return QString();

    const QByteArray encoded = file.readAll().trimmed();
    file.close();
    if (encoded.isEmpty())
        return QString();

    const QByteArray key = obfuscationKey();
    QByteArray payload = QByteArray::fromBase64(encoded);
    for (int i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<char>(payload.at(i) ^ key.at(i % key.size()));

    return QString::fromUtf8(payload);
}

void SudoSession::forgetSavedPassword()
{
    const QString path = savedPasswordFilePath();
    if (!path.isEmpty() && QFile::exists(path))
        QFile::remove(path);
}
