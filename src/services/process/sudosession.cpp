#include "services/process/sudosession.h"

#include <QMetaObject>
#include <QProcess>
#include <QThread>

#include "services/process/commandrunner.h"

SudoSession::SudoSession(QObject *parent)
    : QObject(parent)
{
    // Без sudo пароль не нужен: приложение работает от обычного пользователя.
    if (!CommandRunner::useSudo())
        m_authenticated = true;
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

void SudoSession::authenticate(const QString &password)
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
    m_pendingPassword.fill(QChar('\0'));
    m_pendingPassword.clear();
    CommandRunner::clearPassword();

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

    if (success) {
        CommandRunner::setPassword(m_pendingPassword);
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
