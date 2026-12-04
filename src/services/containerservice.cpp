#include "containerservice.h"

#include <QVariantMap>

#include "data/dbworker.h"
#include "services/commandrunner.h"
#include "services/containerworker.h"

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

    m_workerThread.start();

    refresh();
}

ContainerService::~ContainerService()
{
    if (m_workerThread.isRunning()) {
        m_workerThread.quit();
        if (!m_workerThread.wait(5000))
            m_workerThread.terminate();
    }

    delete m_worker;
    m_worker = nullptr;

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

    for (const QVariant &variant : m_containers) {
        const QVariantMap map = variant.toMap();
        if (map.value(QStringLiteral("id")).toString() == id) {
            engine = map.value(QStringLiteral("engine")).toString();
            identifier = map.value(QStringLiteral("name")).toString();
            if (identifier.isEmpty())
                identifier = map.value(QStringLiteral("id")).toString();
            break;
        }
    }

    if (engine.isEmpty()) {
        setLastError(tr("Контейнер не найден. Обновите список."));
        return;
    }

    setBusy(true);
    emit containerActionRequested(engine, action, identifier);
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
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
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

    const bool opened = m_db.open(m_config.database.host,
                                  m_config.database.port,
                                  m_config.database.name,
                                  m_config.database.user,
                                  m_config.database.password,
                                  m_config.database.connectTimeoutMs);
    if (!opened) {
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }

    if (!m_db.prepareSchema(true)) {
        setLastError(tr("Не удалось подготовить схему БД: %1").arg(m_db.lastError()));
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
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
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
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
        return;
    }

    if (!m_db.detachScriptGroup(containerId, groupId)) {
        setLastError(m_db.lastError());
        return;
    }

    setLastError(QString());
    refresh();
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

        list.append(map);
    }

    m_containers = list;
    emit containersChanged();
}
