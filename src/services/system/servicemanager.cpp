#include "services/system/servicemanager.h"

#include <QMetaObject>
#include <QRegularExpression>
#include <QStringList>
#include <QThread>
#include <QVector>

#include "services/process/commandrunner.h"
#include "services/system/servicedatabasereader.h"
#include "services/system/servicesystemworker.h"

namespace {

constexpr int defaultDatabaseReadIntervalMs = 2000;

} // namespace

ServiceManager::ServiceManager(QObject *parent)
    : QObject(parent)
    , m_config(loadAppConfig())
{
    m_historyLimit = m_config.historyLimit > 0 ? m_config.historyLimit : 100;

    // Read-only подключение интерфейса. Владеет сессией и репозиториями.
    m_database = new ServiceDatabaseReader(m_config, this);

    // Модель, прокси-фильтр и счётчики живут в отдельном контроллере.
    connect(&m_list, &ServiceListController::servicesUpdated,
            this, &ServiceManager::servicesUpdated);
    connect(&m_list, &ServiceListController::countersChanged,
            this, &ServiceManager::countersChanged);
    connect(&m_list, &ServiceListController::searchTextChanged,
            this, &ServiceManager::searchTextChanged);
    connect(&m_list, &ServiceListController::stateFilterChanged,
            this, &ServiceManager::stateFilterChanged);

    // Фоновый поток — единственное место, где выполняется systemctl и
    // пишется состояние в БД.
    m_worker = new ServiceSystemWorker(m_config);
    m_worker->moveToThread(&m_workerThread);

    connect(this, &ServiceManager::refreshRequested,
            m_worker, &ServiceSystemWorker::requestRefresh);
    connect(this, &ServiceManager::actionRequested,
            m_worker, &ServiceSystemWorker::requestAction);

    connect(m_worker, &ServiceSystemWorker::databaseUpdated,
            this, &ServiceManager::onDatabaseUpdated);
    connect(m_worker, &ServiceSystemWorker::databaseStatusChanged,
            this, &ServiceManager::onWorkerDatabaseStatus);
    connect(m_worker, &ServiceSystemWorker::refreshingChanged,
            this, &ServiceManager::onWorkerRefreshingChanged);
    connect(m_worker, &ServiceSystemWorker::actionStateChanged,
            this, &ServiceManager::onWorkerActionState);
    connect(m_worker, &ServiceSystemWorker::actionFinished,
            this, &ServiceManager::actionFinished);
    connect(m_worker, &ServiceSystemWorker::errorOccurred,
            this, &ServiceManager::onWorkerError);

    m_workerThread.start();
    QMetaObject::invokeMethod(m_worker, "initialize", Qt::QueuedConnection);

    // Интерфейс читает только БД. Таймер перечитывает таблицу SERVICE,
    // чтобы подхватывать изменения других клиентов и переподключаться
    // после сбоя.
    const int readInterval = m_config.uiDbRefreshIntervalMs > 0
                                 ? m_config.uiDbRefreshIntervalMs
                                 : defaultDatabaseReadIntervalMs;
    m_dbRefreshTimer.setInterval(readInterval);
    connect(&m_dbRefreshTimer, &QTimer::timeout,
            this, &ServiceManager::reloadFromDatabase);
    m_dbRefreshTimer.start();

    reloadFromDatabase();
}

ServiceManager::~ServiceManager()
{
    m_dbRefreshTimer.stop();

    if (m_workerThread.isRunning()) {
        if (m_worker) {
            QMetaObject::invokeMethod(m_worker, "shutdown",
                                      Qt::BlockingQueuedConnection);
        }

        m_workerThread.quit();
        if (!m_workerThread.wait(5000)) {
            m_workerThread.terminate();
            m_workerThread.wait(2000);
        }
    }

    delete m_worker;
    m_worker = nullptr;
}

QAbstractItemModel *ServiceManager::services()
{
    return m_list.model();
}

bool ServiceManager::busy() const
{
    return m_busy;
}

bool ServiceManager::refreshing() const
{
    return m_refreshing;
}

bool ServiceManager::databaseAvailable() const
{
    return m_database && m_database->isAvailable();
}

QString ServiceManager::databaseError() const
{
    return m_databaseError;
}

QString ServiceManager::databaseWarning() const
{
    return m_databaseWarning;
}

QString ServiceManager::databaseName() const
{
    return m_database ? m_database->databaseName() : QString();
}

QString ServiceManager::lastError() const
{
    return m_lastError;
}

int ServiceManager::serviceCount() const
{
    return m_list.serviceCount();
}

int ServiceManager::activeCount() const
{
    return m_list.activeCount();
}

int ServiceManager::failedCount() const
{
    return m_list.failedCount();
}

QString ServiceManager::actionInProgress() const
{
    return m_actionInProgress;
}

QString ServiceManager::searchText() const
{
    return m_list.searchText();
}

void ServiceManager::setSearchText(const QString &text)
{
    m_list.setSearchText(text);
}

QString ServiceManager::stateFilter() const
{
    return m_list.stateFilter();
}

void ServiceManager::setStateFilter(const QString &filter)
{
    m_list.setStateFilter(filter);
}

void ServiceManager::refresh()
{
    // До ввода пароля sudo опрос systemctl невозможен.
    if (!CommandRunner::credentialsReady())
        return;

    // Не читаем systemctl из интерфейсного потока: просим фоновый поток
    // выполнить внеплановый опрос и записать результат в БД.
    emit refreshRequested();
}

void ServiceManager::performAction(const QString &unitName,
                                   const QString &action)
{
    const QString normalized = action.trimmed().toLower();
    if (!isSupportedAction(normalized)) {
        emit actionFinished(unitName, normalized, false,
                            tr("Неизвестное действие: %1").arg(action));
        return;
    }

    enqueueAction(unitName, normalized);
}

void ServiceManager::startService(const QString &unitName)
{
    performAction(unitName, QStringLiteral("start"));
}

void ServiceManager::stopService(const QString &unitName)
{
    performAction(unitName, QStringLiteral("stop"));
}

void ServiceManager::restartService(const QString &unitName)
{
    performAction(unitName, QStringLiteral("restart"));
}

void ServiceManager::reloadService(const QString &unitName)
{
    performAction(unitName, QStringLiteral("reload"));
}

void ServiceManager::enableService(const QString &unitName)
{
    performAction(unitName, QStringLiteral("enable"));
}

void ServiceManager::disableService(const QString &unitName)
{
    performAction(unitName, QStringLiteral("disable"));
}

void ServiceManager::enqueueAction(const QString &unitName,
                                   const QString &action)
{
    if (!CommandRunner::credentialsReady()) {
        emit actionFinished(unitName, action, false,
                            tr("Требуется пароль sudo."));
        return;
    }

    if (!isKnownUnit(unitName)) {
        emit actionFinished(unitName, action, false,
                            tr("Служба не найдена в списке доступных служб."));
        return;
    }

    emit actionRequested(unitName, action);
}

QVariantList ServiceManager::historyForService(const QString &unitName)
{
    if (unitName.isEmpty())
        return {};

    const QVariantList history = m_database->historyForService(unitName,
                                                               m_historyLimit);

    // Запрос истории мог обнаружить потерю соединения — сразу обновляем
    // состояние БД, не дожидаясь двухсекундного таймера, и убираем из
    // интерфейса данные, которые больше нельзя подтвердить базой.
    if (!m_database->isAvailable())
        m_list.apply({});
    updateDatabaseState();
    return history;
}

QVariantMap ServiceManager::serviceInfo(const QString &unitName) const
{
    return m_list.serviceInfo(unitName);
}

QVariantList ServiceManager::serviceGroups() const
{
    return m_serviceGroups;
}

void ServiceManager::reloadServiceGroups()
{
    if (!m_database)
        return;

    const QVariantList groups = m_database->loadServiceGroups();
    if (m_serviceGroups != groups) {
        m_serviceGroups = groups;
        emit serviceGroupsChanged();
    }
    updateDatabaseState();
}

int ServiceManager::createServiceGroup(const QString &name,
                                       const QString &description)
{
    if (!m_database)
        return -1;

    const int id = m_database->createServiceGroup(name, description);
    if (id <= 0) {
        const QString err = m_database->errorString();
        setLastError(err.isEmpty() ? tr("Не удалось создать группу служб.") : err);
        updateDatabaseState();
        return -1;
    }

    setLastError(QString());
    reloadServiceGroups();
    return id;
}

bool ServiceManager::removeServiceGroup(int groupId)
{
    if (!m_database)
        return false;

    if (!m_database->removeServiceGroup(groupId)) {
        const QString err = m_database->errorString();
        setLastError(err.isEmpty() ? tr("Не удалось удалить группу служб.") : err);
        updateDatabaseState();
        return false;
    }

    setLastError(QString());
    reloadServiceGroups();
    return true;
}

bool ServiceManager::addServiceToGroup(int groupId, const QString &unitName)
{
    if (!m_database)
        return false;

    if (!m_database->addServiceToGroup(groupId, unitName)) {
        const QString err = m_database->errorString();
        setLastError(err.isEmpty() ? tr("Не удалось добавить службу в группу.") : err);
        updateDatabaseState();
        return false;
    }

    setLastError(QString());
    reloadServiceGroups();
    return true;
}

bool ServiceManager::removeServiceFromGroup(int groupId, const QString &unitName)
{
    if (!m_database)
        return false;

    if (!m_database->removeServiceFromGroup(groupId, unitName)) {
        const QString err = m_database->errorString();
        setLastError(err.isEmpty() ? tr("Не удалось удалить службу из группы.") : err);
        updateDatabaseState();
        return false;
    }

    setLastError(QString());
    reloadServiceGroups();
    return true;
}

QVariantList ServiceManager::groupsForService(const QString &unitName)
{
    if (!m_database || unitName.isEmpty())
        return {};

    const QVariantList groups = m_database->loadGroupsForService(unitName);
    updateDatabaseState();
    return groups;
}

void ServiceManager::performGroupAction(int groupId, const QString &action)
{
    const QString normalized = action.trimmed().toLower();
    if (!isSupportedAction(normalized)) {
        setLastError(tr("Неизвестное действие: %1").arg(action));
        return;
    }

    if (!CommandRunner::credentialsReady()) {
        setLastError(tr("Требуется пароль sudo."));
        return;
    }

    if (!m_database)
        return;

    const QStringList members = m_database->loadServiceGroupMembers(groupId);
    if (members.isEmpty()) {
        setLastError(tr("В выбранной группе нет служб."));
        return;
    }

    setLastError(QString());
    for (const QString &unitName : members)
        enqueueAction(unitName, normalized);
}

void ServiceManager::reloadFromDatabase()
{
    QVector<ServiceState> services;

    if (m_database->reload(services)) {
        m_list.apply(services);
        const QVariantList groups = m_database->loadServiceGroups();
        if (m_serviceGroups != groups) {
            m_serviceGroups = groups;
            emit serviceGroupsChanged();
        }
    } else {
        // Единственный источник истины для интерфейса — SQLite.
        // При потере соединения не показываем устаревший снимок из памяти.
        m_list.apply({});
        if (!m_serviceGroups.isEmpty()) {
            m_serviceGroups.clear();
            emit serviceGroupsChanged();
        }
    }

    updateDatabaseState();
}

void ServiceManager::onDatabaseUpdated()
{
    setLastError(QString());
    reloadFromDatabase();
}

void ServiceManager::onWorkerDatabaseStatus(bool available,
                                            const QString &error,
                                            const QString &warning)
{
    m_workerError = available ? QString() : error;
    m_workerWarning = warning;

    if (available && m_database && !m_database->isAvailable()) {
        m_database->resetRetry();
        reloadFromDatabase();
        return;
    }

    updateDatabaseState();
}

void ServiceManager::onWorkerActionState(bool busy,
                                         const QString &currentAction)
{
    if (m_busy == busy && m_actionInProgress == currentAction)
        return;

    m_busy = busy;
    m_actionInProgress = currentAction;
    emit busyChanged();
}

void ServiceManager::onWorkerRefreshingChanged(bool refreshing)
{
    if (m_refreshing == refreshing)
        return;

    m_refreshing = refreshing;
    emit refreshingChanged();
}

void ServiceManager::onWorkerError(const QString &message)
{
    setLastError(message);
}

void ServiceManager::updateDatabaseState()
{
    const bool available = databaseAvailable();

    QString error = m_database->errorString();
    if (error.isEmpty())
        error = m_workerError;

    QStringList warnings;
    const QString readWarning = m_database->warningString();
    if (!readWarning.isEmpty())
        warnings.append(readWarning);
    if (!m_workerWarning.isEmpty() && m_workerWarning != readWarning)
        warnings.append(m_workerWarning);

    const QString warning = warnings.join(QStringLiteral("; "));

    if (m_databaseAvailabilityKnown
        && m_lastDatabaseAvailable == available
        && m_databaseError == error
        && m_databaseWarning == warning) {
        return;
    }

    m_databaseAvailabilityKnown = true;
    m_lastDatabaseAvailable = available;
    m_databaseError = error;
    m_databaseWarning = warning;
    emit databaseChanged();
}

void ServiceManager::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;

    m_lastError = error;
    emit lastErrorChanged();
}

bool ServiceManager::isKnownUnit(const QString &unitName) const
{
    static const QRegularExpression unitPattern(
        QStringLiteral("^[A-Za-z0-9_.@:\\-]+\\.service$"));

    return unitPattern.match(unitName).hasMatch() && m_list.contains(unitName);
}

bool ServiceManager::isSupportedAction(const QString &action)
{
    static const QStringList actions = {
        QStringLiteral("start"),
        QStringLiteral("stop"),
        QStringLiteral("restart"),
        QStringLiteral("reload"),
        QStringLiteral("enable"),
        QStringLiteral("disable")
    };

    return actions.contains(action);
}
