#pragma once

#include <QObject>
#include <QStringList>
#include <QVector>

#include "data/containerinfo.h"

// Опрашивает docker / podman и выполняет действия над контейнерами.
//
// QProcess создаётся внутри рабочего потока: ни интерфейсный поток, ни
// какой-либо другой поток не запускает процессы напрямую.
class ContainerWorker : public QObject
{
    Q_OBJECT

public:
    explicit ContainerWorker(QObject *parent = nullptr);

    // Доступность движков в PATH.
    bool dockerAvailable() const;
    bool podmanAvailable() const;

    // Опрос состояния всех контейнеров обоих движков.
    Q_INVOKABLE void pollContainers();

    // Действие над контейнером: start, stop, restart, rm.
    Q_INVOKABLE void containerAction(const QString &engine,
                                     const QString &action,
                                     const QString &identifier);

signals:
    // Результат опроса: список контейнеров с признаком доступности движков.
    void containersPolled(QVector<ContainerInfo> containers,
                          bool dockerAvailable, bool podmanAvailable);

    // Результат действия: Erfolg, сообщение.
    void containerActionFinished(bool success, const QString &message);
    void errorOccurred(const QString &message);

private:
    bool m_dockerAvailable = false;
    bool m_podmanAvailable = false;

    void refreshAvailability();
    QVector<ContainerInfo> parseContainerList(const QByteArray &output,
                                              const QString &engine);

    // Запустить команду (от sudo через CommandRunner) и проверить код возврата.
    static bool commandSucceeds(const QString &program,
                                const QStringList &arguments,
                                int timeoutMs);
};
