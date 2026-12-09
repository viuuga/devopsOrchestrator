#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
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

    // Список всех образов docker + podman.
    Q_INVOKABLE void listImages();

    // Скачать образ с Docker Hub / registry: docker pull image / podman pull image.
    Q_INVOKABLE void pullImage(const QString &engine, const QString &image);

    // Создать контейнер. Если dockerfilePath не пустой — сначала docker/podman build.
    Q_INVOKABLE void createContainer(const QString &engine,
                                     const QString &image,
                                     const QString &name,
                                     const QString &dockerfilePath,
                                     const QString &buildContext);

    // Проверить, есть ли скрипт по пути внутри контейнера.
    Q_INVOKABLE void scriptExistsInContainer(const QString &requestId,
                                             const QString &engine,
                                             const QString &identifier,
                                             const QString &containerPath);

    // Скопировать скрипт с хоста в контейнер по пути containerPath.
    Q_INVOKABLE void copyScriptToContainer(const QString &engine,
                                           const QString &identifier,
                                           const QString &hostPath,
                                           const QString &containerPath);

    // Запустить скрипт ВНУТРИ контейнера по пути containerPath: docker/podman exec ... bash path.
    Q_INVOKABLE void runContainerScript(const QString &engine,
                                        const QString &identifier,
                                        const QString &containerPath);

signals:
    // Результат опроса: список контейнеров с признаком доступности движков.
    void containersPolled(QVector<ContainerInfo> containers,
                          bool dockerAvailable, bool podmanAvailable);

    // Результат действия: Erfolg, сообщение.
    void containerActionFinished(bool success, const QString &message);
    void errorOccurred(const QString &message);

    void imagesListed(QVariantList images);
    void imagePulled(bool success, const QString &message);
    void containerCreated(bool success, const QString &message);
    void scriptExistenceChecked(const QString &requestId, bool exists,
                                const QString &message);
    void scriptCopied(bool success, const QString &message);
    void containerScriptFinished(bool success, const QString &message,
                                 const QString &output);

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

    static bool runSync(const QString &program, const QStringList &arguments,
                        int timeoutMs, QByteArray *stdOut = nullptr,
                        QByteArray *stdErr = nullptr);

    QVariantList parseImageList(const QByteArray &output, const QString &engine) const;
};
