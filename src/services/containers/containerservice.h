#pragma once

#include <QElapsedTimer>
#include <QMap>
#include <QObject>
#include <QThread>
#include <QVariantList>

#include "config/appconfig.h"
#include "data/containerinfo.h"
#include "data/dbworker.h"

class ContainerWorker;
class ContainerImageWorker;
class ContainerScriptWorker;

// Фасад управления контейнерами Docker / Podman для QML.
//
// Весь SQL — через dbWorker (dbworker.cpp). Опрашивание docker/podman и
// запуск действий — через ContainerWorker в отдельном потоке (QProcess
// только там). Интерфейс читает контейнеры только из PostgreSQL.
class ContainerService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList containers READ containers NOTIFY containersChanged)
    // Все группы bash-скриптов (SCRIPT_GROUP) для привязки к контейнерам.
    Q_PROPERTY(QVariantList scriptGroups READ scriptGroups NOTIFY scriptGroupsChanged)
    // Все отдельные bash-скрипты (BASH_SCRIPT) для привязки к контейнерам.
    Q_PROPERTY(QVariantList allScripts READ allScripts NOTIFY allScriptsChanged)
    // Все образы docker/podman для создания контейнера.
    Q_PROPERTY(QVariantList images READ images NOTIFY imagesChanged)
    Q_PROPERTY(bool dockerAvailable READ dockerAvailable NOTIFY enginesChanged)
    Q_PROPERTY(bool podmanAvailable READ podmanAvailable NOTIFY enginesChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool databaseAvailable READ databaseAvailable NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseError READ databaseError NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseName READ databaseName NOTIFY databaseChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit ContainerService(QObject *parent = nullptr);
    ~ContainerService() override;

    QVariantList containers() const;
    QVariantList scriptGroups() const;
    QVariantList allScripts() const;
    QVariantList images() const;

    bool dockerAvailable() const;
    bool podmanAvailable() const;

    bool busy() const;
    bool databaseAvailable() const;
    QString databaseError() const;
    QString databaseName() const;
    QString lastError() const;

    // Опрос контейнеров через docker/podman, запись в БД и обновление UI.
    Q_INVOKABLE void refresh();

    // Действие над контейнером (start / stop / restart / rm).
    Q_INVOKABLE void containerAction(const QString &id,
                                     const QString &action);

    // Привязать / отвязать группу bash-скриптов (SCRIPT_GROUP) к контейнеру.
    Q_INVOKABLE void attachScriptGroup(const QString &containerId, int groupId);
    Q_INVOKABLE void detachScriptGroup(const QString &containerId, int groupId);
    // Группы, привязанные к конкретному контейнеру.
    Q_INVOKABLE QVariantList attachedScriptGroups(const QString &containerId) const;

    // ---- Создание контейнера ----
    Q_INVOKABLE void refreshImages();
    Q_INVOKABLE void pullImage(const QString &engine, const QString &image);
    Q_INVOKABLE void createContainer(const QString &engine,
                                     const QString &image,
                                     const QString &name,
                                     const QString &dockerfilePath,
                                     const QString &buildContext);

    // ---- Отдельные скрипты, привязанные к контейнеру ----
    Q_INVOKABLE QVariantList containerScripts(const QString &containerId) const;
    Q_INVOKABLE bool attachScriptToContainer(const QString &containerId, int scriptId,
                                             const QString &containerScriptPath);
    Q_INVOKABLE bool detachScriptFromContainer(const QString &containerId, int scriptId);
    Q_INVOKABLE bool setContainerScriptPath(const QString &containerId, int scriptId,
                                            const QString &containerScriptPath);

    // Есть ли скрипт по пути внутри контейнера.
    Q_INVOKABLE void checkScriptInContainer(const QString &requestId,
                                            const QString &containerId,
                                            const QString &containerPath);
    // Скопировать скрипт с хоста в контейнер по пути containerPath.
    Q_INVOKABLE void copyScriptToContainer(const QString &containerId,
                                           const QString &hostPath,
                                           const QString &containerPath);

    // Запустить скрипт внутри контейнера по пути containerPath.
    Q_INVOKABLE void runContainerScript(const QString &containerId,
                                        const QString &containerPath);

    // ---- Интерактивное файловое дерево контейнера ----
    Q_INVOKABLE void listDirectory(const QString &containerId, const QString &path);
    Q_INVOKABLE void readFileInContainer(const QString &containerId, const QString &filePath);
    Q_INVOKABLE void writeFileInContainer(const QString &containerId, const QString &filePath,
                                          const QString &content);
    Q_INVOKABLE void createDirectoryInContainer(const QString &containerId, const QString &dirPath);
    Q_INVOKABLE void deleteEntryInContainer(const QString &containerId, const QString &path);

signals:
    void containersChanged();
    void scriptGroupsChanged();
    void allScriptsChanged();
    void imagesChanged();
    void containerScriptsChanged();
    void enginesChanged();
    void busyChanged();
    void databaseChanged();
    void lastErrorChanged();

    void imagePulled(bool success, const QString &message);
    void containerCreated(bool success, const QString &message);
    void scriptExistenceChecked(const QString &requestId, bool exists, const QString &message);
    void scriptCopied(bool success, const QString &message);
    void containerScriptStarted(const QString &containerPath);
    void containerScriptOutput(const QString &stream, const QString &chunk);
    void containerScriptFinished(bool success, const QString &message, const QString &output);

    void directoryListed(bool success, const QString &path,
                         const QVariantList &entries, const QString &error);
    void fileRead(bool success, const QString &filePath,
                  const QString &content, const QString &error);
    void fileWritten(bool success, const QString &filePath, const QString &error);
    void entryCreated(bool success, const QString &path, const QString &error);
    void entryDeleted(bool success, const QString &path, const QString &error);

    // В фоновый поток.
    void pollRequested();
    void containerActionRequested(const QString &engine,
                                  const QString &action,
                                  const QString &identifier);
    void listImagesRequested();
    void pullImageRequested(const QString &engine, const QString &image);
    void createContainerRequested(const QString &engine, const QString &image,
                                  const QString &name, const QString &dockerfilePath,
                                  const QString &buildContext);
    void scriptExistsRequested(const QString &requestId, const QString &engine,
                               const QString &identifier, const QString &containerPath);
    void copyScriptRequested(const QString &engine, const QString &identifier,
                             const QString &hostPath, const QString &containerPath);
    void runContainerScriptRequested(const QString &engine, const QString &identifier,
                                     const QString &containerPath);
    void listDirectoryRequested(const QString &engine, const QString &identifier,
                                const QString &path);
    void readFileRequested(const QString &engine, const QString &identifier,
                           const QString &filePath);
    void writeFileRequested(const QString &engine, const QString &identifier,
                            const QString &filePath, const QString &content);
    void createDirectoryRequested(const QString &engine, const QString &identifier,
                                  const QString &dirPath);
    void deleteEntryRequested(const QString &engine, const QString &identifier,
                              const QString &path);

private slots:
    void onContainersPolled(QVector<ContainerInfo> containers,
                            bool dockerAvailable, bool podmanAvailable);
    void onImagesListed(QVariantList images);
    void onImagePulled(bool success, const QString &message);
    void onContainerCreated(bool success, const QString &message);
    void onScriptExistenceChecked(const QString &requestId, bool exists, const QString &message);
    void onScriptCopied(bool success, const QString &message);
    void onContainerScriptFinished(bool success, const QString &message, const QString &output);
    void onContainerActionFinished(bool success, const QString &message);
    void onWorkerError(const QString &message);

private:
    bool ensureConnected();
    void closeConnection();
    // Найти контейнер по Container_id; заполнить engine + идентификатор
    // (name, либо id). errorMessage заполняется при неудаче.
    bool resolveContainer(const QString &containerId, QString &engine,
                          QString &identifier, QString &errorMessage) const;
    void updateDatabaseState();
    void setLastError(const QString &error);
    void setBusy(bool busy);
    void rebuildContainers(const QVector<ContainerInfo> &containers);
    void reloadScriptGroups();
    void reloadAllScripts();

    AppConfig m_config;
    dbWorker m_db;

    QThread m_workerThread;
    ContainerWorker *m_worker = nullptr;
    ContainerImageWorker *m_imageWorker = nullptr;
    ContainerScriptWorker *m_scriptWorker = nullptr;
    QElapsedTimer m_retryTimer;

    QVariantList m_containers;
    QVariantList m_images;
    QVariantList m_allScripts;
    bool m_dockerAvailable = false;
    bool m_podmanAvailable = false;
    bool m_busy = false;
    QVariantList m_scriptGroups;
    QMap<QString, QVariantList> m_containerScripts;
    bool m_databaseKnown = false;
    bool m_lastDatabaseAvailable = false;
    QString m_lastDatabaseError;
    QString m_lastError;
};
