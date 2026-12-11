#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

// Образы Docker/Podman: список, загрузка (pull), создание контейнера из образа
// или Dockerfile. Выделено из ContainerWorker; все команды — в фоновом потоке
// через CommandRunner (ContainerProcess::runSync).
class ContainerImageWorker : public QObject
{
    Q_OBJECT

public:
    explicit ContainerImageWorker(QObject *parent = nullptr);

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

signals:
    void imagesListed(QVariantList images);
    void imagePulled(bool success, const QString &message);
    void containerCreated(bool success, const QString &message);

private:
    bool m_dockerAvailable = false;
    bool m_podmanAvailable = false;

    void refreshAvailability();
};
