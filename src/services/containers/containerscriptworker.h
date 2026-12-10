#pragma once

#include <QObject>
#include <QString>

// Работа со скриптами ВНУТРИ контейнера: проверка наличия, копирование с
// хоста, запуск. Выделено из ContainerWorker. QProcess — только в фоновом
// потоке через CommandRunner.
class ContainerScriptWorker : public QObject
{
    Q_OBJECT

public:
    explicit ContainerScriptWorker(QObject *parent = nullptr);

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
    void scriptExistenceChecked(const QString &requestId, bool exists,
                                const QString &message);
    void scriptCopied(bool success, const QString &message);
    void containerScriptFinished(bool success, const QString &message,
                                 const QString &output);
};
