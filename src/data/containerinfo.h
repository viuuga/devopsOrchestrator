#pragma once

#include <QString>

// Информация о контейнере Docker/Podman, полученная из CLI и хранимая в БД.
//
// Контейнеры не являются systemd-службами: их состояние опрашивается через
// docker/podman в фоновом потоке, записывается в таблицу CONTAINER, а
// интерфейс читает только из базы.
struct ContainerInfo
{
    QString id;         // идентификатор контейнера (host config ID / name)
    QString name;
    QString image;
    QString engine;     // "docker" или "podman"
    QString state;      // running, exited, created, paused, ...
    QString status;     //человекочитаемый статус (Up X секунд, Exited 0 и т.п.)

    bool operator==(const ContainerInfo &other) const
    {
        return id == other.id && name == other.name && image == other.image
            && engine == other.engine && state == other.state
            && status == other.status;
    }

    bool operator!=(const ContainerInfo &other) const
    {
        return !(*this == other);
    }
};
