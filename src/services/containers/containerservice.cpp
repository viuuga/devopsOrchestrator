#include "services/containers/containerservice.h"

#include <QFileInfo>
#include <QVariantList>
#include <QVariantMap>

#include "data/dbworker.h"
#include "services/process/commandrunner.h"
#include "services/containers/containerimageworker.h"
#include "services/containers/containerscriptworker.h"
#include "services/containers/containerworker.h"

namespace {

constexpr int defaultRetryIntervalMs = 30000;

} // namespace

ContainerService::ContainerService(QObject *parent)
    : QObject(parent)
    , m_config(loadAppConfig())
    , m_db(this)
{
    m_worker = new ContainerWorker;
    m_worker->moveToThread(&m_workerThread);

    // Образы / создание контейнера.
    m_imageWorker = new ContainerImageWorker;
    m_imageWorker->moveToThread(&m_workerThread);

    // Скрипты внутри контейнера.
    m_scriptWorker = new ContainerScriptWorker;
    m_scriptWorker->moveToThread(&m_workerThread);

    // --- Жизненный цикл контейнеров и опрос ---
    connect(this, &ContainerService::pollRequested,
            m_worker, &ContainerWorker::pollContainers);
    connect(this, &ContainerService::containerActionRequested,
            m_worker, &ContainerWorker::containerAction);
    connect(m_worker, &ContainerWorker::containersPolled,
            this, &ContainerService::onContainersPolled);
    connect(m_worker, &ContainerWorker::containerActionFinished,
            this, &ContainerService::onContainerActionFinished);
    connect(m_worker, &ContainerWorker::errorOccurred,
            this, &ContainerService::onWorkerError);

    // --- Образы и создание контейнера ---
    connect(this, &ContainerService::listImagesRequested,
            m_imageWorker, &ContainerImageWorker::listImages);
    connect(this, &ContainerService::pullImageRequested,
            m_imageWorker, &ContainerImageWorker::pullImage);
    connect(this, &ContainerService::createContainerRequested,
            m_imageWorker, &ContainerImageWorker::createContainer);
    connect(m_imageWorker, &ContainerImageWorker::imagesListed,
            this, &ContainerService::onImagesListed);
    connect(m_imageWorker, &ContainerImageWorker::imagePulled,
            this, &ContainerService::onImagePulled);
    connect(m_imageWorker, &ContainerImageWorker::containerCreated,
            this, &ContainerService::onContainerCreated);

    // --- Скрипты в контейнере ---
    connect(this, &ContainerService::scriptExistsRequested,
            m_scriptWorker, &ContainerScriptWorker::scriptExistsInContainer);
    connect(this, &ContainerService::copyScriptRequested,
            m_scriptWorker, &ContainerScriptWorker::copyScriptToContainer);
    connect(this, &ContainerService::runContainerScriptRequested,
            m_scriptWorker, &ContainerScriptWorker::runContainerScript);
    connect(this, &ContainerService::listDirectoryRequested,
            m_scriptWorker, &ContainerScriptWorker::listDirectory);
    connect(this, &ContainerService::readFileRequested,
            m_scriptWorker, &ContainerScriptWorker::readFileInContainer);
    connect(this, &ContainerService::writeFileRequested,
            m_scriptWorker, &ContainerScriptWorker::writeFileInContainer);
    connect(this, &ContainerService::createDirectoryRequested,
            m_scriptWorker, &ContainerScriptWorker::createDirectoryInContainer);
    connect(this, &ContainerService::deleteEntryRequested,
            m_scriptWorker, &ContainerScriptWorker::deleteEntryInContainer);

    connect(m_scriptWorker, &ContainerScriptWorker::scriptExistenceChecked,
            this, &ContainerService::onScriptExistenceChecked);
    connect(m_scriptWorker, &ContainerScriptWorker::scriptCopied,
            this, &ContainerService::onScriptCopied);
    connect(m_scriptWorker, &ContainerScriptWorker::containerScriptStarted,
            this, &ContainerService::containerScriptStarted);
    connect(m_scriptWorker, &ContainerScriptWorker::containerScriptOutput,
            this, &ContainerService::containerScriptOutput);
    connect(m_scriptWorker, &ContainerScriptWorker::containerScriptFinished,
            this, &ContainerService::onContainerScriptFinished);

    connect(m_scriptWorker, &ContainerScriptWorker::directoryListed,
            this, &ContainerService::directoryListed);
    connect(m_scriptWorker, &ContainerScriptWorker::fileRead,
            this, &ContainerService::fileRead);
    connect(m_scriptWorker, &ContainerScriptWorker::fileWritten,
            this, &ContainerService::fileWritten);
    connect(m_scriptWorker, &ContainerScriptWorker::entryCreated,
            this, &ContainerService::entryCreated);
    connect(m_scriptWorker, &ContainerScriptWorker::entryDeleted,
            this, &ContainerService::entryDeleted);

    m_workerThread.start();

    refresh();
}

ContainerService::~ContainerService()
{
    if (m_workerThread.isRunning()) {
        m_workerThread.quit();
        if (!m_workerThread.wait(5000)) {
            m_workerThread.terminate();
            m_workerThread.wait(2000);
        }
    }

    delete m_worker;
    m_worker = nullptr;
    delete m_imageWorker;
    m_imageWorker = nullptr;
    delete m_scriptWorker;
    m_scriptWorker = nullptr;

    m_db.close();
}

QVariantList ContainerService::containers() const
{
    return m_containers;
}

QVariantList ContainerService::scriptGroups() const
{
    return m_scriptGroups;
}

QVariantList ContainerService::allScripts() const
{
    return m_allScripts;
}

QVariantList ContainerService::images() const
{
    return m_images;
}

bool ContainerService::dockerAvailable() const
{
    return m_dockerAvailable;
}

bool ContainerService::podmanAvailable() const
{
    return m_podmanAvailable;
}

bool ContainerService::busy() const
{
    return m_busy;
}

bool ContainerService::databaseAvailable() const
{
    return m_db.isOpen();
}

QString ContainerService::databaseError() const
{
    return m_db.lastError();
}

QString ContainerService::databaseName() const
{
    return m_db.databaseName();
}

QString ContainerService::lastError() const
{
    return m_lastError;
}

void ContainerService::refresh()
{
    // До ввода пароля sudo опрос docker/podman невозможен. После
    // авторизации интерфейс вызовет refresh повторно.
    if (!CommandRunner::credentialsReady())
        return;

    if (!ensureConnected()) {
        if (!m_containers.isEmpty()) {
            m_containers.clear();
            emit containersChanged();
        }
        updateDatabaseState();
        return;
    }

    // Опрашиваем docker/podman; запись в БД и обновление интерфейса —
    // в слоте onContainersPolled, после получения данных из CLI.
    setBusy(true);
    emit pollRequested();
}

void ContainerService::containerAction(const QString &id,
                                       const QString &action)
{
    if (!CommandRunner::credentialsReady()) {
        setLastError(tr("Требуется пароль sudo."));
        return;
    }

    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(id, engine, identifier, errorMessage)) {
        setLastError(errorMessage);
        return;
    }

    setBusy(true);
    emit containerActionRequested(engine, action, identifier);
}

bool ContainerService::resolveContainer(const QString &containerId,
                                        QString &engine,
                                        QString &identifier,
                                        QString &errorMessage) const
{
    engine.clear();
    identifier.clear();

    for (const QVariant &variant : m_containers) {
        const QVariantMap map = variant.toMap();
        if (map.value(QStringLiteral("id")).toString() != containerId)
            continue;

        engine = map.value(QStringLiteral("engine")).toString();
        identifier = map.value(QStringLiteral("name")).toString();
        if (identifier.isEmpty())
            identifier = map.value(QStringLiteral("id")).toString();
        break;
    }

    if (engine.isEmpty()) {
        errorMessage = tr("Контейнер не найден. Обновите список.");
        return false;
    }

    errorMessage.clear();
    return true;
}

void ContainerService::onContainersPolled(
    QVector<ContainerInfo> containers, bool dockerAvailable,
    bool podmanAvailable)
{
    setBusy(false);

    m_dockerAvailable = dockerAvailable;
    m_podmanAvailable = podmanAvailable;
    emit enginesChanged();

    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к SQLite: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return;
    }

    if (!m_db.syncContainers(containers)) {
        setLastError(m_db.lastError());
        m_db.close();
        updateDatabaseState();
        return;
    }

    const QVector<ContainerInfo> stored = m_db.loadContainers();
    if (!m_db.lastError().isEmpty()) {
        setLastError(m_db.lastError());
        m_db.close();
        updateDatabaseState();
        return;
    }

    rebuildContainers(stored);
    reloadScriptGroups();
    reloadAllScripts();
    setLastError(QString());
    updateDatabaseState();
}

void ContainerService::onContainerActionFinished(bool success,
                                                 const QString &message)
{
    setBusy(false);

    if (!message.isEmpty()) {
        if (success)
            setLastError(QString());
        else
            setLastError(message);
    }

    // Действие может изменить состояние контейнеров — опрашиваем снова.
    refresh();
}

void ContainerService::onWorkerError(const QString &message)
{
    setBusy(false);
    setLastError(message);
}

void ContainerService::onImagesListed(QVariantList images)
{
    m_images = images;
    emit imagesChanged();
}

void ContainerService::onImagePulled(bool success, const QString &message)
{
    if (success) {
        setLastError(QString());
        refreshImages();
        refresh();
    } else {
        setLastError(message);
    }
    emit imagePulled(success, message);
}

void ContainerService::onContainerCreated(bool success, const QString &message)
{
    if (success) {
        setLastError(QString());
        refreshImages();
        refresh();
    } else {
        setLastError(message);
    }
    emit containerCreated(success, message);
}

void ContainerService::onScriptExistenceChecked(const QString &requestId, bool exists,
                                                const QString &message)
{
    emit scriptExistenceChecked(requestId, exists, message);
}

void ContainerService::onScriptCopied(bool success, const QString &message)
{
    if (success)
        setLastError(QString());
    else
        setLastError(message);
    emit scriptCopied(success, message);
    emit containerScriptsChanged();
}

void ContainerService::onContainerScriptFinished(bool success, const QString &message,
                                                 const QString &output)
{
    if (success)
        setLastError(QString());
    else
        setLastError(message);
    emit containerScriptFinished(success, message, output);
}

bool ContainerService::ensureConnected()
{
    if (m_db.isOpen())
        return true;

    const int retryInterval = m_config.database.retryIntervalMs > 0
                                  ? m_config.database.retryIntervalMs
                                  : defaultRetryIntervalMs;

    if (m_retryTimer.isValid() && m_retryTimer.elapsed() < retryInterval)
        return false;

    m_retryTimer.restart();
    m_db.close();

    const bool opened = m_db.open(m_config.database.path,
                                  m_config.database.busyTimeoutMs);
    if (!opened) {
        setLastError(tr("Нет подключения к SQLite: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }

    if (!m_db.verifySchema()) {
        setLastError(tr("Не найдены таблицы БД: %1").arg(m_db.lastError()));
        m_db.close();
        updateDatabaseState();
        return false;
    }

    return true;
}

void ContainerService::closeConnection()
{
    m_db.close();
}

void ContainerService::updateDatabaseState()
{
    const bool available = databaseAvailable();
    const QString error = available ? QString() : m_db.lastError();

    if (m_databaseKnown && m_lastDatabaseAvailable == available
        && m_lastDatabaseError == error) {
        return;
    }

    m_databaseKnown = true;
    m_lastDatabaseAvailable = available;
    m_lastDatabaseError = error;
    emit databaseChanged();
}

void ContainerService::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;

    m_lastError = error;
    emit lastErrorChanged();
}

void ContainerService::setBusy(bool busy)
{
    if (m_busy == busy)
        return;

    m_busy = busy;
    emit busyChanged();
}

void ContainerService::attachScriptGroup(const QString &containerId, int groupId)
{
    if (containerId.isEmpty() || groupId <= 0)
        return;

    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к SQLite: %1").arg(m_db.lastError()));
        return;
    }

    if (!m_db.attachScriptGroup(containerId, groupId)) {
        setLastError(m_db.lastError());
        return;
    }

    setLastError(QString());
    // Перечитать контейнеры и привязки.
    refresh();
}

void ContainerService::detachScriptGroup(const QString &containerId, int groupId)
{
    if (containerId.isEmpty() || groupId <= 0)
        return;

    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к SQLite: %1").arg(m_db.lastError()));
        return;
    }

    if (!m_db.detachScriptGroup(containerId, groupId)) {
        setLastError(m_db.lastError());
        return;
    }

    setLastError(QString());
    refresh();
}

void ContainerService::refreshImages()
{
    if (!CommandRunner::credentialsReady())
        return;
    emit listImagesRequested();
}

void ContainerService::pullImage(const QString &engine, const QString &image)
{
    if (!CommandRunner::credentialsReady()) {
        setLastError(tr("Требуется пароль sudo."));
        return;
    }
    emit pullImageRequested(engine, image);
}

void ContainerService::createContainer(const QString &engine,
                                       const QString &image,
                                       const QString &name,
                                       const QString &dockerfilePath,
                                       const QString &buildContext)
{
    if (!CommandRunner::credentialsReady()) {
        setLastError(tr("Требуется пароль sudo."));
        return;
    }
    emit createContainerRequested(engine, image, name, dockerfilePath, buildContext);
}

QVariantList ContainerService::containerScripts(const QString &containerId) const
{
    return m_containerScripts.value(containerId);
}

bool ContainerService::attachScriptToContainer(const QString &containerId, int scriptId,
                                               const QString &containerScriptPath)
{
    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к SQLite: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }

    QString hostPath;
    for (const QVariant &v : m_allScripts) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toInt() == scriptId) {
            hostPath = m.value(QStringLiteral("filePath")).toString();
            break;
        }
    }

    QString resolvedPath = containerScriptPath.trimmed();
    if (resolvedPath.endsWith(QLatin1Char('/')) && !hostPath.isEmpty())
        resolvedPath += QFileInfo(hostPath).fileName();

    if (!m_db.attachScriptToContainer(containerId, scriptId, resolvedPath)) {
        setLastError(m_db.lastError());
        return false;
    }

    setLastError(QString());
    // Автоматически копируем скрипт в указанную директорию контейнера.
    if (!hostPath.isEmpty())
        copyScriptToContainer(containerId, hostPath, resolvedPath);

    refresh(); // перечитать привязки; rebuildContainers обновит m_containerScripts
    return true;
}

bool ContainerService::detachScriptFromContainer(const QString &containerId, int scriptId)
{
    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к SQLite: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }
    if (!m_db.detachScriptFromContainer(containerId, scriptId)) {
        setLastError(m_db.lastError());
        return false;
    }
    setLastError(QString());
    refresh();
    return true;
}

bool ContainerService::setContainerScriptPath(const QString &containerId, int scriptId,
                                              const QString &containerScriptPath)
{
    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к SQLite: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }
    if (!m_db.setContainerScriptPath(containerId, scriptId, containerScriptPath)) {
        setLastError(m_db.lastError());
        return false;
    }
    setLastError(QString());
    refresh();
    return true;
}

void ContainerService::checkScriptInContainer(const QString &requestId,
                                              const QString &containerId,
                                              const QString &containerPath)
{
    if (!CommandRunner::credentialsReady()) {
        emit scriptExistenceChecked(requestId, false, tr("Требуется пароль sudo."));
        return;
    }

    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        emit scriptExistenceChecked(requestId, false, errorMessage);
        return;
    }
    emit scriptExistsRequested(requestId, engine, identifier, containerPath);
}

void ContainerService::copyScriptToContainer(const QString &containerId,
                                             const QString &hostPath,
                                             const QString &containerPath)
{
    if (!CommandRunner::credentialsReady()) {
        setLastError(tr("Требуется пароль sudo."));
        return;
    }
    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        setLastError(errorMessage);
        return;
    }
    emit copyScriptRequested(engine, identifier, hostPath, containerPath);
}

void ContainerService::runContainerScript(const QString &containerId,
                                          const QString &containerPath)
{
    if (!CommandRunner::credentialsReady()) {
        setLastError(tr("Требуется пароль sudo."));
        return;
    }
    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        setLastError(errorMessage);
        return;
    }
    emit runContainerScriptRequested(engine, identifier, containerPath);
}

void ContainerService::listDirectory(const QString &containerId, const QString &path)
{
    if (!CommandRunner::credentialsReady()) {
        emit directoryListed(false, path, {}, tr("Требуется пароль sudo."));
        return;
    }
    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        emit directoryListed(false, path, {}, errorMessage);
        return;
    }
    emit listDirectoryRequested(engine, identifier, path);
}

void ContainerService::readFileInContainer(const QString &containerId, const QString &filePath)
{
    if (!CommandRunner::credentialsReady()) {
        emit fileRead(false, filePath, QString(), tr("Требуется пароль sudo."));
        return;
    }
    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        emit fileRead(false, filePath, QString(), errorMessage);
        return;
    }
    emit readFileRequested(engine, identifier, filePath);
}

void ContainerService::writeFileInContainer(const QString &containerId, const QString &filePath,
                                            const QString &content)
{
    if (!CommandRunner::credentialsReady()) {
        emit fileWritten(false, filePath, tr("Требуется пароль sudo."));
        return;
    }
    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        emit fileWritten(false, filePath, errorMessage);
        return;
    }
    emit writeFileRequested(engine, identifier, filePath, content);
}

void ContainerService::createDirectoryInContainer(const QString &containerId, const QString &dirPath)
{
    if (!CommandRunner::credentialsReady()) {
        emit entryCreated(false, dirPath, tr("Требуется пароль sudo."));
        return;
    }
    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        emit entryCreated(false, dirPath, errorMessage);
        return;
    }
    emit createDirectoryRequested(engine, identifier, dirPath);
}

void ContainerService::deleteEntryInContainer(const QString &containerId, const QString &path)
{
    if (!CommandRunner::credentialsReady()) {
        emit entryDeleted(false, path, tr("Требуется пароль sudo."));
        return;
    }
    QString engine;
    QString identifier;
    QString errorMessage;
    if (!resolveContainer(containerId, engine, identifier, errorMessage)) {
        emit entryDeleted(false, path, errorMessage);
        return;
    }
    emit deleteEntryRequested(engine, identifier, path);
}

QVariantList ContainerService::attachedScriptGroups(const QString &containerId) const
{
    QVariantList result;

    for (const QVariant &variant : m_containers) {
        const QVariantMap map = variant.toMap();
        if (map.value(QStringLiteral("id")).toString() != containerId)
            continue;

        const QVariantList groups = map.value(QStringLiteral("scriptGroups")).toList();
        for (const QVariant &group : groups)
            result.append(group);
        break;
    }

    return result;
}

void ContainerService::reloadAllScripts()
{
    QVariantList list;
    if (m_db.isOpen()) {
        const QVector<ScriptInfo> scripts = m_db.loadScripts(0);
        list.reserve(scripts.size());
        for (const ScriptInfo &script : scripts) {
            QVariantMap map;
            map.insert(QStringLiteral("id"), script.id);
            map.insert(QStringLiteral("groupId"), script.groupId);
            map.insert(QStringLiteral("name"), script.name);
            map.insert(QStringLiteral("filePath"), script.filePath); // путь на хосте (уже в БД)
            map.insert(QStringLiteral("description"), script.description);
            list.append(map);
        }
    }
    m_allScripts = list;
    emit allScriptsChanged();
}

void ContainerService::reloadScriptGroups()
{
    QVariantList list;

    if (m_db.isOpen()) {
        const QVector<ScriptGroup> groups = m_db.loadScriptGroups();
        list.reserve(groups.size());
        for (const ScriptGroup &group : groups) {
            QVariantMap map;
            map.insert(QStringLiteral("id"), group.id);
            map.insert(QStringLiteral("name"), group.name);
            map.insert(QStringLiteral("workDirectory"), group.workDirectory);
            map.insert(QStringLiteral("description"), group.description);
            list.append(map);
        }
    }

    m_scriptGroups = list;
    emit scriptGroupsChanged();
}

void ContainerService::rebuildContainers(const QVector<ContainerInfo> &containers)
{
    QVariantList list;
    list.reserve(containers.size());
    m_containerScripts.clear();

    for (const ContainerInfo &container : containers) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), container.id);
        map.insert(QStringLiteral("name"), container.name);
        map.insert(QStringLiteral("image"), container.image);
        map.insert(QStringLiteral("engine"), container.engine);
        map.insert(QStringLiteral("state"), container.state);
        map.insert(QStringLiteral("status"), container.status);

        QVariantList scriptGroups;
        const QVector<ScriptGroup> attached = m_db.loadContainerScriptGroups(container.id);
        scriptGroups.reserve(attached.size());
        for (const ScriptGroup &group : attached) {
            QVariantMap groupMap;
            groupMap.insert(QStringLiteral("id"), group.id);
            groupMap.insert(QStringLiteral("name"), group.name);
            groupMap.insert(QStringLiteral("workDirectory"), group.workDirectory);
            groupMap.insert(QStringLiteral("description"), group.description);
            scriptGroups.append(groupMap);
        }
        map.insert(QStringLiteral("scriptGroups"), scriptGroups);

        // Отдельные скрипты, привязанные к контейнеру + путь внутри контейнера.
        const QVariantList containerScriptsList = m_db.loadContainerScripts(container.id);
        map.insert(QStringLiteral("containerScripts"), containerScriptsList);
        m_containerScripts.insert(container.id, containerScriptsList);

        list.append(map);
    }

    m_containers = list;

    emit containersChanged();
    emit containerScriptsChanged();
}
