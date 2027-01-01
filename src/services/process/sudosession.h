#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QThread>

// Пароль sudo на время одной сессии приложения.
//
// Пароль не сохраняется на диск и не попадает в командную строку: он
// передаётся sudo через stdin. После успешной проверки пароль доступен
// CommandRunner из любого потока.
class SudoSession : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool required READ required CONSTANT)
    Q_PROPERTY(bool authenticated READ authenticated NOTIFY authenticatedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool rememberPassword READ rememberPassword NOTIFY rememberPasswordChanged)

public:
    explicit SudoSession(QObject *parent = nullptr);
    ~SudoSession() override;

    bool required() const;
    bool authenticated() const;
    bool busy() const;
    bool rememberPassword() const;

    // Проверить пароль и сохранить его до конца сессии (и опционально
    // в локальном профиле пользователя вне репозитория).
    Q_INVOKABLE void authenticate(const QString &password, bool remember = false);

    // Забыть пароль (в памяти и в локальном профиле пользователя).
    Q_INVOKABLE void clear();

signals:
    void authenticatedChanged();
    void busyChanged();
    void rememberPasswordChanged();
    void authenticationFailed(const QString &message);

private slots:
    void onValidationFinished(bool success, const QString &error, quint64 generation);

private:
    void setBusy(bool busy);
    void setRememberPassword(bool remember);
    static QString savedPasswordFilePath();
    static QByteArray obfuscationKey();
    static bool savePasswordToProfile(const QString &password);
    static QString loadPasswordFromProfile();
    static void forgetSavedPassword();

    QPointer<QThread> m_authThread;
    QString m_pendingPassword;
    quint64 m_validationGeneration = 0;
    bool m_authenticated = false;
    bool m_busy = false;
    bool m_rememberPassword = false;
    bool m_rememberOnSuccess = false;
    bool m_autoAuthenticating = false;
};
