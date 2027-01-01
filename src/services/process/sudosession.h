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

public:
    explicit SudoSession(QObject *parent = nullptr);
    ~SudoSession() override;

    bool required() const;
    bool authenticated() const;
    bool busy() const;

    // Проверить пароль и сохранить его до конца сессии.
    Q_INVOKABLE void authenticate(const QString &password);

    // Забыть пароль (например, при выходе).
    Q_INVOKABLE void clear();

signals:
    void authenticatedChanged();
    void busyChanged();
    void authenticationFailed(const QString &message);

private slots:
    void onValidationFinished(bool success, const QString &error, quint64 generation);

private:
    void setBusy(bool busy);

    QPointer<QThread> m_authThread;
    QString m_pendingPassword;
    quint64 m_validationGeneration = 0;
    bool m_authenticated = false;
    bool m_busy = false;
};
