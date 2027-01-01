#include "dbworker.h"

#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QTime>
#include <QVariantMap>

#include "data/databasesession.h"
#include "data/databasetransaction.h"

namespace {

constexpr int maximumNameLength = 500;
constexpr int maximumStatusLength = 50;
constexpr int maximumUnitNameLength = 500;
constexpr int maximumWorkDirectoryLength = 2000;
constexpr int maximumDescriptionLength = 1000;

QString shortened(const QString &value, int maximumLength)
{
    return value.size() <= maximumLength ? value : value.left(maximumLength);
}

ServiceState serviceFromDatabase(const QString &unitName, const QString &description,
                                 const QString &status, const QString &loadState,
                                 const QString &unitFileState, int mainPid)
{
    ServiceState service;
    service.unitName = unitName;
    service.description = description;

    const int separator = status.indexOf(QLatin1Char('/'));
    if (separator >= 0) {
        service.activeState = status.left(separator);
        service.subState = status.mid(separator + 1);
    } else {
        service.activeState = status;
        service.subState.clear();
    }

    if (service.activeState.isEmpty())
        service.activeState = QStringLiteral("inactive");
    if (service.subState.isEmpty())
        service.subState = QStringLiteral("dead");

    service.loadState = loadState.isEmpty() ? QStringLiteral("loaded") : loadState;
    service.unitFileState = unitFileState;
    service.mainPid = mainPid;
    service.refreshCapabilities();

    return service;
}

} // namespace

dbWorker::dbWorker(QObject *parent)
    : QObject(parent)
{
}

dbWorker::~dbWorker()
{
    close();
}

bool dbWorker::open(const QString &databasePath, int busyTimeoutMs)
{
    close();
    setError(QString());

    m_session = std::make_unique<DatabaseSession>();
    const bool opened = m_session->open(databasePath, busyTimeoutMs);
    if (!opened) {
        setError(m_session->lastError());
        m_session.reset();
        return false;
    }
    emit connectionStateChanged(true);
    return true;
}

void dbWorker::close()
{
    const bool wasOpen = isOpen();
    if (m_session) {
        m_session->close();
        m_session.reset();
    }
    if (wasOpen)
        emit connectionStateChanged(false);
}

bool dbWorker::isOpen() const
{
    return m_session && m_session->isOpen();
}

QString dbWorker::databaseName() const
{
    if (m_session && m_session->isOpen())
        return m_session->database().databaseName();
    return QString();
}

QString dbWorker::lastError() const
{
    return m_error;
}

QString dbWorker::warningString() const
{
    return m_warning;
}

bool dbWorker::ensureOpen()
{
    if (m_session && m_session->isOpen())
        return true;
    setError(QStringLiteral("Нет подключения к SQLite."));
    return false;
}

void dbWorker::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    if (!error.isEmpty())
        emit dbError(error);
}

void dbWorker::setWarning(const QString &warning)
{
    if (m_warning == warning)
        return;
    m_warning = warning;
}

QVector<ServiceState> dbWorker::loadServices()
{
    QVector<ServiceState> services;
    m_error.clear();

    if (!ensureOpen()) {
        services.clear();
        return services;
    }

    QSqlQuery query(m_session->database());
    if (!query.exec(QStringLiteral(
            "SELECT system_name, name, status, load_state, unit_file_state, main_pid "
            "FROM service "
            "WHERE system_name IS NOT NULL "
            "ORDER BY system_name"))) {
        m_error = query.lastError().text();
        return services;
    }

    while (query.next()) {
        services.append(serviceFromDatabase(query.value(0).toString(),
                                            query.value(1).toString(),
                                            query.value(2).toString(),
                                            query.value(3).toString(),
                                            query.value(4).toString(),
                                            query.value(5).toInt()));
    }
    return services;
}


bool dbWorker::loadPreviousStatuses(QHash<QString, QString> &previous)
{
    QSqlQuery query(m_session->database());
    if (!query.exec(QStringLiteral(
            "SELECT system_name, status "
            "FROM service "
            "WHERE system_name IS NOT NULL"))) {
        m_error = query.lastError().text();
        return false;
    }
    while (query.next())
        previous.insert(query.value(0).toString(), query.value(1).toString());
    return true;
}


bool dbWorker::syncServices(const QVector<ServiceState> &services)
{
    m_error.clear();

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return false;
    }

    QSqlDatabase &db = m_session->database();
    DatabaseTransaction transaction(db);
    if (!transaction.begin()) {
        m_error = QStringLiteral("Не удалось начать транзакцию: %1")
                      .arg(transaction.lastError());
        return false;
    }

    QHash<QString, QString> previousStatuses;
    if (!loadPreviousStatuses(previousStatuses)) {
        transaction.rollback();
        return false;
    }

    const auto fail = [&transaction, this](const QSqlQuery &query) {
        m_error = query.lastError().text();
        transaction.rollback();
        return false;
    };

    QSqlQuery update(db);
    if (!update.prepare(QStringLiteral(
            "UPDATE service "
            "SET name = :name, status = :status, "
            "load_state = :load_state, unit_file_state = :unit_file_state, "
            "main_pid = :main_pid, updated_at = CURRENT_TIMESTAMP "
            "WHERE system_name = :system_name"))) {
        return fail(update);
    }

    QSqlQuery insert(db);
    if (!insert.prepare(QStringLiteral(
            "INSERT INTO service "
            "(system_name, name, status, load_state, unit_file_state, main_pid, updated_at) "
            "VALUES (:system_name, :name, :status, :load_state, :unit_file_state, "
            "        :main_pid, CURRENT_TIMESTAMP)"))) {
        return fail(insert);
    }

    QSqlQuery idQuery(db);
    if (!idQuery.prepare(QStringLiteral(
            "SELECT id FROM service WHERE system_name = :system_name "
            "ORDER BY id LIMIT 1"))) {
        return fail(idQuery);
    }

    QSqlQuery change(db);
    if (!change.prepare(QStringLiteral(
            "INSERT INTO service_status_change "
            "(new_status, previous_status, changed_at, service_id) "
            "VALUES (:new_status, :previous_status, CURRENT_TIMESTAMP, :service_id)"))) {
        return fail(change);
    }

    for (const ServiceState &service : services) {
        const QString systemName = shortened(service.unitName, maximumNameLength);
        const QString name = shortened(service.description, maximumNameLength);
        const QString status = shortened(service.statusKey(), maximumStatusLength);
        const QString loadState = shortened(service.loadState, maximumStatusLength);
        const QString unitFileState = shortened(service.unitFileState,
                                                maximumStatusLength);
        const QString previousStatus = previousStatuses.value(systemName);

        update.bindValue(QStringLiteral(":name"), name);
        update.bindValue(QStringLiteral(":status"), status);
        update.bindValue(QStringLiteral(":load_state"), loadState);
        update.bindValue(QStringLiteral(":unit_file_state"), unitFileState);
        update.bindValue(QStringLiteral(":main_pid"), service.mainPid);
        update.bindValue(QStringLiteral(":system_name"), systemName);

        if (!update.exec())
            return fail(update);

        if (update.numRowsAffected() == 0) {
            insert.bindValue(QStringLiteral(":system_name"), systemName);
            insert.bindValue(QStringLiteral(":name"), name);
            insert.bindValue(QStringLiteral(":status"), status);
            insert.bindValue(QStringLiteral(":load_state"), loadState);
            insert.bindValue(QStringLiteral(":unit_file_state"), unitFileState);
            insert.bindValue(QStringLiteral(":main_pid"), service.mainPid);

            if (!insert.exec()) {
                const QString insertError = insert.lastError().text();
                if (!update.exec() || update.numRowsAffected() == 0) {
                    m_error = insertError.isEmpty()
                        ? update.lastError().text()
                        : insertError;
                    transaction.rollback();
                    return false;
                }
            }
        }

        if (previousStatus.isEmpty() || previousStatus == status)
            continue;

        idQuery.bindValue(QStringLiteral(":system_name"), systemName);
        if (!idQuery.exec())
            return fail(idQuery);

        if (!idQuery.next()) {
            m_error = QStringLiteral("Служба %1 отсутствует в таблице service.")
                          .arg(systemName);
            transaction.rollback();
            return false;
        }

        const QVariant serviceId = idQuery.value(0);

        change.bindValue(QStringLiteral(":new_status"), status);
        change.bindValue(QStringLiteral(":previous_status"), previousStatus);
        change.bindValue(QStringLiteral(":service_id"), serviceId);

        if (!change.exec())
            return fail(change);
    }

    if (!transaction.commit()) {
        m_error = QStringLiteral("Не удалось зафиксировать транзакцию: %1")
                      .arg(transaction.lastError());
        return false;
    }
    return true;
}


QVariantList dbWorker::loadHistory(const QString &unitName, int limit)
{
    QVariantList result;
    m_error.clear();

    if (limit <= 0)
        limit = 100;
    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return result;
    }
    if (unitName.isEmpty())
        return result;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT c.previous_status, c.new_status, c.changed_at "
        "FROM service_status_change c "
        "JOIN service d ON d.id = c.service_id "
        "WHERE d.system_name = :system_name "
        "ORDER BY c.changed_at DESC, c.id DESC "
        "LIMIT :limit"));
    query.bindValue(QStringLiteral(":system_name"),
                    shortened(unitName, maximumUnitNameLength));
    query.bindValue(QStringLiteral(":limit"), limit);

    if (!query.exec()) {
        m_error = query.lastError().text();
        if (m_error.isEmpty())
            m_error = QStringLiteral("Не удалось прочитать историю службы.");
        return result;
    }

    while (query.next()) {
        QVariantMap row;
        row.insert(QStringLiteral("previous"), query.value(0).toString());
        row.insert(QStringLiteral("current"), query.value(1).toString());

        const QVariant timeValue = query.value(2);
        QDateTime time = timeValue.toDateTime();
        if (!time.isValid() && timeValue.toDate().isValid())
            time = QDateTime(timeValue.toDate(), QTime(0, 0));
        row.insert(QStringLiteral("time"), time);
        result.append(row);
    }
    return result;
}


QVector<ScriptGroup> dbWorker::loadScriptGroups()
{
    QVector<ScriptGroup> list;
    m_error.clear();

    if (!ensureOpen())
        return list;

    QSqlQuery query(m_session->database());
    if (!query.exec(QStringLiteral(
            "SELECT id, name, work_directory, description "
            "FROM script_group "
            "ORDER BY name"))) {
        m_error = query.lastError().text();
        return list;
    }

    while (query.next()) {
        ScriptGroup group;
        group.id = query.value(0).toInt();
        group.name = query.value(1).toString();
        group.workDirectory = query.value(2).toString();
        group.description = query.value(3).toString();
        list.append(group);
    }
    return list;
}


QVector<ScriptInfo> dbWorker::loadScripts(int groupId)
{
    QVector<ScriptInfo> list;
    m_error.clear();

    if (!ensureOpen())
        return list;

    // groupId <= 0 — все скрипты без фильтра по группе.
    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT id, group_id, file_path, name, description "
        "FROM bash_script "
        "WHERE group_id = :group_id OR :group_id <= 0 "
        "ORDER BY name"));
    query.bindValue(QStringLiteral(":group_id"), groupId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return list;
    }

    while (query.next()) {
        ScriptInfo script;
        script.id = query.value(0).toInt();
        script.groupId = query.value(1).toInt();
        script.filePath = query.value(2).toString();
        script.name = query.value(3).toString();
        script.description = query.value(4).toString();
        list.append(script);
    }
    return list;
}


int dbWorker::createGroup(const QString &name, const QString &workDirectory,
                          const QString &description)
{
    m_error.clear();

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return 0;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO script_group (name, work_directory, description) "
        "VALUES (:name, :work_directory, :description) "
        "RETURNING id"));
    query.bindValue(QStringLiteral(":name"), shortened(name, maximumNameLength));
    query.bindValue(QStringLiteral(":work_directory"),
                    shortened(workDirectory, maximumWorkDirectoryLength));
    query.bindValue(QStringLiteral(":description"),
                    shortened(description, maximumDescriptionLength));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return 0;
    }
    if (!query.next()) {
        m_error = QStringLiteral("Группа не была создана: БД не вернула идентификатор.");
        return 0;
    }

    return query.value(0).toInt();
}


int dbWorker::createScript(int groupId, const QString &name,
                           const QString &filePath,
                           const QString &description)
{
    m_error.clear();

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return 0;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO bash_script (group_id, file_path, name, description) "
        "VALUES (:group_id, :file_path, :name, :description) "
        "RETURNING id"));
    if (groupId > 0)
        query.bindValue(QStringLiteral(":group_id"), groupId);
    else
        query.bindValue(QStringLiteral(":group_id"), QVariant());
    query.bindValue(QStringLiteral(":file_path"), shortened(filePath, 1000));
    query.bindValue(QStringLiteral(":name"), shortened(name, maximumNameLength));
    query.bindValue(QStringLiteral(":description"),
                    shortened(description, maximumDescriptionLength));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return 0;
    }
    if (!query.next()) {
        m_error = QStringLiteral("Скрипт не был создан: БД не вернула идентификатор.");
        return 0;
    }

    return query.value(0).toInt();
}


bool dbWorker::removeScript(int scriptId)
{
    m_error.clear();

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return false;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral("DELETE "
                                 "FROM bash_script "
                                 "WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), scriptId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}


bool dbWorker::removeGroup(int groupId)
{
    m_error.clear();

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return false;
    }

    QSqlDatabase &db = m_session->database();
    DatabaseTransaction transaction(db);
    if (!transaction.begin()) {
        m_error = QStringLiteral("Не удалось начать транзакцию: %1")
                      .arg(transaction.lastError());
        return false;
    }

    QSqlQuery scripts(db);
    scripts.prepare(QStringLiteral("DELETE FROM bash_script "
                                   "WHERE group_id = :group_id"));
    scripts.bindValue(QStringLiteral(":group_id"), groupId);
    if (!scripts.exec()) {
        m_error = scripts.lastError().text();
        transaction.rollback();
        return false;
    }

    QSqlQuery group(db);
    group.prepare(QStringLiteral("DELETE FROM script_group "
                                 "WHERE id = :group_id"));
    group.bindValue(QStringLiteral(":group_id"), groupId);
    if (!group.exec()) {
        m_error = group.lastError().text();
        transaction.rollback();
        return false;
    }

    if (!transaction.commit()) {
        m_error = QStringLiteral("Не удалось зафиксировать транзакцию: %1")
                      .arg(transaction.lastError());
        return false;
    }
    return true;
}


QVector<ContainerInfo> dbWorker::loadContainers()
{
    QVector<ContainerInfo> list;
    m_error.clear();

    if (!ensureOpen())
        return list;

    QSqlQuery query(m_session->database());
    if (!query.exec(QStringLiteral(
            "SELECT container_id, name, image, engine, state, status "
            "FROM container "
            "ORDER BY engine, name"))) {
        m_error = query.lastError().text();
        return list;
    }

    while (query.next()) {
        ContainerInfo container;
        container.id = query.value(0).toString();
        container.name = query.value(1).toString();
        container.image = query.value(2).toString();
        container.engine = query.value(3).toString();
        container.state = query.value(4).toString();
        container.status = query.value(5).toString();
        list.append(container);
    }
    return list;
}


bool dbWorker::syncContainers(const QVector<ContainerInfo> &containers)
{
    m_error.clear();

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return false;
    }

    QSqlDatabase &db = m_session->database();
    DatabaseTransaction transaction(db);
    if (!transaction.begin()) {
        m_error = QStringLiteral("Не удалось начать транзакцию: %1")
                      .arg(transaction.lastError());
        return false;
    }

    QSqlQuery insert(db);
    if (!insert.prepare(QStringLiteral(
            "INSERT INTO container "
            "(container_id, name, image, engine, state, status) "
            "VALUES (:container_id, :name, :image, :engine, :state, :status) "
            "ON CONFLICT (container_id) DO UPDATE SET "
            "name = EXCLUDED.name, "
            "image = EXCLUDED.image, "
            "engine = EXCLUDED.engine, "
            "state = EXCLUDED.state, "
            "status = EXCLUDED.status"))) {
        m_error = insert.lastError().text();
        transaction.rollback();
        return false;
    }

    for (const ContainerInfo &container : containers) {
        insert.bindValue(QStringLiteral(":container_id"), container.id);
        insert.bindValue(QStringLiteral(":name"), shortened(container.name, 500));
        insert.bindValue(QStringLiteral(":image"), shortened(container.image, 1000));
        insert.bindValue(QStringLiteral(":engine"), shortened(container.engine, 32));
        insert.bindValue(QStringLiteral(":state"), shortened(container.state, 64));
        insert.bindValue(QStringLiteral(":status"), shortened(container.status, 200));

        if (!insert.exec()) {
            m_error = insert.lastError().text();
            transaction.rollback();
            return false;
        }
    }

    QSqlQuery remove(db);
    if (containers.isEmpty()) {
        if (!remove.exec(QStringLiteral("DELETE FROM container"))) {
            m_error = remove.lastError().text();
            transaction.rollback();
            return false;
        }
    } else {
        QStringList placeholders;
        placeholders.reserve(containers.size());
        for (int i = 0; i < containers.size(); ++i)
            placeholders.append(QStringLiteral(":id%1").arg(i));

        if (!remove.prepare(QStringLiteral(
                "DELETE FROM container WHERE container_id NOT IN (%1)")
                                .arg(placeholders.join(QStringLiteral(", "))))) {
            m_error = remove.lastError().text();
            transaction.rollback();
            return false;
        }
        for (int i = 0; i < containers.size(); ++i)
            remove.bindValue(QStringLiteral(":id%1").arg(i), containers.at(i).id);

        if (!remove.exec()) {
            m_error = remove.lastError().text();
            transaction.rollback();
            return false;
        }
    }

    if (!transaction.commit()) {
        m_error = QStringLiteral("Не удалось зафиксировать транзакцию: %1")
                      .arg(transaction.lastError());
        return false;
    }
    return true;
}


bool dbWorker::attachScriptGroup(const QString &containerId, int groupId)
{
    m_error.clear();

    if (containerId.isEmpty() || groupId <= 0) {
        m_error = QStringLiteral("Некорректный контейнер или группа.");
        return false;
    }

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return false;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO container_script_group (container_id, group_id) "
        "VALUES (:container_id, :group_id) "
        "ON CONFLICT (container_id, group_id) DO NOTHING"));
    query.bindValue(QStringLiteral(":container_id"), shortened(containerId, 500));
    query.bindValue(QStringLiteral(":group_id"), groupId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}


bool dbWorker::detachScriptGroup(const QString &containerId, int groupId)
{
    m_error.clear();

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return false;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "DELETE FROM container_script_group "
        "WHERE container_id = :container_id AND group_id = :group_id"));
    query.bindValue(QStringLiteral(":container_id"), containerId);
    query.bindValue(QStringLiteral(":group_id"), groupId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}


QVector<ScriptGroup> dbWorker::loadContainerScriptGroups(const QString &containerId)
{
    QVector<ScriptGroup> list;
    m_error.clear();

    if (!ensureOpen())
        return list;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT g.id, g.name, g.work_directory, g.description "
        "FROM script_group g "
        "JOIN container_script_group c ON c.group_id = g.id "
        "WHERE c.container_id = :container_id "
        "ORDER BY g.name"));
    query.bindValue(QStringLiteral(":container_id"), containerId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return list;
    }

    while (query.next()) {
        ScriptGroup group;
        group.id = query.value(0).toInt();
        group.name = query.value(1).toString();
        group.workDirectory = query.value(2).toString();
        group.description = query.value(3).toString();
        list.append(group);
    }
    return list;
}


bool dbWorker::attachScriptToContainer(const QString &containerId, int scriptId,
                                       const QString &containerScriptPath)
{
    m_error.clear();

    if (containerId.isEmpty() || scriptId <= 0 || containerScriptPath.trimmed().isEmpty()) {
        m_error = QStringLiteral("Некорректный контейнер, скрипт или путь в контейнере.");
        return false;
    }

    if (!ensureOpen())
        return false;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO container_script_link "
        "(container_id, bash_script_id, container_script_path) "
        "VALUES (:container_id, :script_id, :container_script_path) "
        "ON CONFLICT (container_id, bash_script_id) "
        "DO UPDATE SET container_script_path = EXCLUDED.container_script_path"));
    query.bindValue(QStringLiteral(":container_id"), shortened(containerId, 500));
    query.bindValue(QStringLiteral(":script_id"), scriptId);
    query.bindValue(QStringLiteral(":container_script_path"),
                    shortened(containerScriptPath.trimmed(), 2000));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}


bool dbWorker::detachScriptFromContainer(const QString &containerId, int scriptId)
{
    m_error.clear();

    if (containerId.isEmpty() || scriptId <= 0) {
        m_error = QStringLiteral("Некорректный контейнер или скрипт.");
        return false;
    }

    if (!ensureOpen())
        return false;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "DELETE FROM container_script_link "
        "WHERE container_id = :container_id "
        "  AND bash_script_id = :script_id"));
    query.bindValue(QStringLiteral(":container_id"), containerId);
    query.bindValue(QStringLiteral(":script_id"), scriptId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}


bool dbWorker::setContainerScriptPath(const QString &containerId, int scriptId,
                                      const QString &containerScriptPath)
{
    m_error.clear();

    if (containerId.isEmpty() || scriptId <= 0 || containerScriptPath.trimmed().isEmpty()) {
        m_error = QStringLiteral("Некорректный контейнер, скрипт или путь в контейнере.");
        return false;
    }

    if (!ensureOpen())
        return false;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "UPDATE container_script_link "
        "SET container_script_path = :container_script_path "
        "WHERE container_id = :container_id "
        "  AND bash_script_id = :script_id"));
    query.bindValue(QStringLiteral(":container_id"), containerId);
    query.bindValue(QStringLiteral(":script_id"), scriptId);
    query.bindValue(QStringLiteral(":container_script_path"),
                    shortened(containerScriptPath.trimmed(), 2000));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}


QVariantList dbWorker::loadContainerScripts(const QString &containerId)
{
    QVariantList list;
    m_error.clear();

    if (!ensureOpen())
        return list;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT s.id, s.name, s.file_path, s.description, s.group_id, "
        "       l.container_script_path "
        "FROM container_script_link l "
        "JOIN bash_script s ON s.id = l.bash_script_id "
        "WHERE l.container_id = :container_id "
        "ORDER BY s.name"));
    query.bindValue(QStringLiteral(":container_id"), containerId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return list;
    }

    while (query.next()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), query.value(0).toInt());
        map.insert(QStringLiteral("name"), query.value(1).toString());
        map.insert(QStringLiteral("filePath"), query.value(2).toString());      // путь на хосте
        map.insert(QStringLiteral("description"), query.value(3).toString());
        map.insert(QStringLiteral("groupId"), query.value(4).toInt());
        map.insert(QStringLiteral("containerScriptPath"), query.value(5).toString()); // путь в контейнере
        list.append(map);
    }
    return list;
}


bool dbWorker::saveScriptLog(int scriptId, const QString &logPath)
{
    m_error.clear();

    if (scriptId <= 0 || logPath.trimmed().isEmpty()) {
        m_error = QStringLiteral("Некорректный скрипт или путь к логу.");
        return false;
    }

    if (!ensureOpen()) {
        m_error = QStringLiteral("Нет подключения к SQLite.");
        return false;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO logs (bash_script_id, log_path) "
        "VALUES (:script_id, :log_path)"));
    query.bindValue(QStringLiteral(":script_id"), scriptId);
    query.bindValue(QStringLiteral(":log_path"), shortened(logPath.trimmed(), 1000));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }
    return true;
}


QVariantList dbWorker::loadScriptLogs(int scriptId, int limit)
{
    QVariantList list;
    m_error.clear();

    if (scriptId <= 0)
        return list;
    if (limit <= 0)
        limit = 100;
    if (!ensureOpen())
        return list;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT id, log_path, logged_at "
        "FROM logs "
        "WHERE bash_script_id = :script_id "
        "ORDER BY logged_at DESC, id DESC "
        "LIMIT :limit"));
    query.bindValue(QStringLiteral(":script_id"), scriptId);
    query.bindValue(QStringLiteral(":limit"), limit);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return list;
    }

    while (query.next()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), query.value(0).toInt());
        map.insert(QStringLiteral("logPath"), query.value(1).toString());

        const QVariant timeValue = query.value(2);
        QDateTime time = timeValue.toDateTime();
        if (!time.isValid() && timeValue.toDate().isValid())
            time = QDateTime(timeValue.toDate(), QTime(0, 0));
        map.insert(QStringLiteral("loggedAt"), time.isValid() ? time.toLocalTime() : time);
        list.append(map);
    }
    return list;
}


bool dbWorker::verifySchema()
{
    m_error.clear();

    if (!ensureOpen())
        return false;

    const QStringList requiredTables = {
        QStringLiteral("service"),
        QStringLiteral("service_status_change"),
        QStringLiteral("script_group"),
        QStringLiteral("bash_script"),
        QStringLiteral("container"),
        QStringLiteral("container_script_group"),
        QStringLiteral("container_script_link"),
        QStringLiteral("logs"),
        QStringLiteral("service_group"),
        QStringLiteral("service_group_member")
    };

    QSqlDatabase &db = m_session->database();

    auto allTablesExist = [&db, &requiredTables](QString *missingTable, QString *errorOut) -> bool {
        QSqlQuery query(db);
        if (!query.exec(QStringLiteral(
                "SELECT name FROM sqlite_master WHERE type = 'table'"))) {
            if (errorOut)
                *errorOut = query.lastError().text();
            return false;
        }
        QSet<QString> existing;
        while (query.next())
            existing.insert(query.value(0).toString());
        for (const QString &table : requiredTables) {
            if (!existing.contains(table)) {
                if (missingTable)
                    *missingTable = table;
                return false;
            }
        }
        return true;
    };

    QString missingTable;
    QString checkError;
    if (allTablesExist(&missingTable, &checkError))
        return true;

    if (!checkError.isEmpty()) {
        m_error = checkError;
        return false;
    }

    static const QStringList schemaStatements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS script_group ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "name TEXT NOT NULL, "
            "work_directory TEXT, "
            "description TEXT, "
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS bash_script ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "group_id INTEGER, "
            "name TEXT NOT NULL, "
            "file_path TEXT NOT NULL, "
            "description TEXT, "
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, "
            "FOREIGN KEY (group_id) REFERENCES script_group (id) ON DELETE SET NULL)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS bash_script_group_idx "
            "ON bash_script (group_id)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS service ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "system_name TEXT NOT NULL UNIQUE, "
            "name TEXT, "
            "status TEXT, "
            "load_state TEXT, "
            "unit_file_state TEXT, "
            "main_pid INTEGER, "
            "updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS service_status_change ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "service_id INTEGER NOT NULL, "
            "previous_status TEXT NOT NULL, "
            "new_status TEXT NOT NULL, "
            "changed_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, "
            "FOREIGN KEY (service_id) REFERENCES service (id) ON DELETE CASCADE)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS service_status_change_service_idx "
            "ON service_status_change (service_id, changed_at DESC)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS container ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "container_id TEXT NOT NULL UNIQUE, "
            "name TEXT NOT NULL, "
            "image TEXT, "
            "engine TEXT, "
            "state TEXT, "
            "status TEXT, "
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS container_engine_idx "
            "ON container (engine)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS container_state_idx "
            "ON container (state)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS container_status_change ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "container_id INTEGER NOT NULL, "
            "previous_status TEXT NOT NULL, "
            "new_status TEXT NOT NULL, "
            "changed_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, "
            "FOREIGN KEY (container_id) REFERENCES container (id) ON DELETE CASCADE)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS container_status_change_container_idx "
            "ON container_status_change (container_id, changed_at DESC)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS container_script_group ("
            "container_id TEXT NOT NULL, "
            "group_id INTEGER NOT NULL, "
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, "
            "PRIMARY KEY (container_id, group_id), "
            "FOREIGN KEY (container_id) REFERENCES container (container_id) ON DELETE CASCADE, "
            "FOREIGN KEY (group_id) REFERENCES script_group (id) ON DELETE CASCADE)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS container_script_group_group_idx "
            "ON container_script_group (group_id)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS container_script_link ("
            "container_id TEXT NOT NULL, "
            "bash_script_id INTEGER NOT NULL, "
            "container_script_path TEXT NOT NULL, "
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, "
            "PRIMARY KEY (container_id, bash_script_id), "
            "FOREIGN KEY (container_id) REFERENCES container (container_id) ON DELETE CASCADE, "
            "FOREIGN KEY (bash_script_id) REFERENCES bash_script (id) ON DELETE CASCADE)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS container_script_link_script_idx "
            "ON container_script_link (bash_script_id)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS logs ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "bash_script_id INTEGER NOT NULL, "
            "log_path TEXT NOT NULL, "
            "logged_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, "
            "FOREIGN KEY (bash_script_id) REFERENCES bash_script (id) ON DELETE CASCADE)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS logs_bash_script_idx "
            "ON logs (bash_script_id, logged_at DESC)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS service_group ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT, "
            "name TEXT NOT NULL, "
            "description TEXT, "
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS service_group_member ("
            "group_id INTEGER NOT NULL, "
            "service_system_name TEXT NOT NULL, "
            "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, "
            "PRIMARY KEY (group_id, service_system_name), "
            "FOREIGN KEY (group_id) REFERENCES service_group (id) ON DELETE CASCADE)"),
        QStringLiteral(
            "CREATE INDEX IF NOT EXISTS service_group_member_service_idx "
            "ON service_group_member (service_system_name)")
    };

    DatabaseTransaction transaction(db);
    if (!transaction.begin()) {
        m_error = QStringLiteral("Не удалось начать транзакцию инициализации БД: %1")
                      .arg(transaction.lastError());
        return false;
    }

    QSqlQuery ddlQuery(db);
    for (const QString &statement : schemaStatements) {
        if (!ddlQuery.exec(statement)) {
            m_error = ddlQuery.lastError().text();
            transaction.rollback();
            return false;
        }
    }

    if (!transaction.commit()) {
        m_error = QStringLiteral("Не удалось зафиксировать схему БД: %1")
                      .arg(transaction.lastError());
        return false;
    }

    missingTable.clear();
    checkError.clear();
    if (!allTablesExist(&missingTable, &checkError)) {
        m_error = !checkError.isEmpty()
            ? checkError
            : QStringLiteral("Таблица %1 не найдена после инициализации SQLite.")
                  .arg(missingTable);
        return false;
    }

    return true;
}


QVariantList dbWorker::loadServiceGroups()
{
    QVariantList groups;
    m_error.clear();

    if (!ensureOpen())
        return groups;

    QSqlQuery query(m_session->database());
    if (!query.exec(QStringLiteral(
            "SELECT g.id, g.name, g.description, "
            "       m.service_system_name, "
            "       COALESCE(s.name, ''), "
            "       COALESCE(s.status, ''), "
            "       COALESCE(s.load_state, ''), "
            "       COALESCE(s.unit_file_state, ''), "
            "       COALESCE(s.main_pid, 0) "
            "FROM service_group g "
            "LEFT JOIN service_group_member m ON m.group_id = g.id "
            "LEFT JOIN service s ON s.system_name = m.service_system_name "
            "ORDER BY g.name ASC, g.id ASC, m.service_system_name ASC"))) {
        m_error = query.lastError().text();
        return groups;
    }

    int currentGroupId = -1;
    QVariantMap currentGroup;
    QVariantList currentMembers;
    int activeCount = 0;
    int failedCount = 0;

    auto flushCurrent = [&]() {
        if (currentGroupId < 0)
            return;
        currentGroup.insert(QStringLiteral("serviceCount"), currentMembers.size());
        currentGroup.insert(QStringLiteral("activeCount"), activeCount);
        currentGroup.insert(QStringLiteral("failedCount"), failedCount);
        currentGroup.insert(QStringLiteral("members"), currentMembers);
        groups.append(currentGroup);
    };

    while (query.next()) {
        const int groupId = query.value(0).toInt();
        if (groupId != currentGroupId) {
            flushCurrent();
            currentGroupId = groupId;
            currentGroup = QVariantMap();
            currentGroup.insert(QStringLiteral("id"), groupId);
            currentGroup.insert(QStringLiteral("name"), query.value(1).toString());
            currentGroup.insert(QStringLiteral("description"), query.value(2).toString());
            currentMembers.clear();
            activeCount = 0;
            failedCount = 0;
        }

        const QVariant unitVariant = query.value(3);
        if (unitVariant.isNull())
            continue;

        const QString unitName = unitVariant.toString();
        if (unitName.isEmpty())
            continue;

        const ServiceState st = serviceFromDatabase(
            unitName,
            query.value(4).toString(),
            query.value(5).toString(),
            query.value(6).toString(),
            query.value(7).toString(),
            query.value(8).toInt());

        if (st.activeState == QLatin1String("active"))
            ++activeCount;
        else if (st.activeState == QLatin1String("failed"))
            ++failedCount;

        QVariantMap memberMap;
        memberMap.insert(QStringLiteral("unitName"), st.unitName);
        memberMap.insert(QStringLiteral("description"), st.description);
        memberMap.insert(QStringLiteral("activeState"), st.activeState);
        memberMap.insert(QStringLiteral("subState"), st.subState);
        memberMap.insert(QStringLiteral("unitFileState"), st.unitFileState);
        memberMap.insert(QStringLiteral("loadState"), st.loadState);
        memberMap.insert(QStringLiteral("canStart"), st.canStart);
        memberMap.insert(QStringLiteral("canStop"), st.canStop);
        memberMap.insert(QStringLiteral("canReload"), st.canReload);
        currentMembers.append(memberMap);
    }
    flushCurrent();

    return groups;
}

int dbWorker::createServiceGroup(const QString &name, const QString &description)
{
    m_error.clear();

    if (!ensureOpen())
        return -1;

    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) {
        m_error = QStringLiteral("Название группы не может быть пустым.");
        return -1;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO service_group (name, description) "
        "VALUES (:name, :description) "
        "RETURNING id"));
    query.bindValue(QStringLiteral(":name"), shortened(trimmedName, maximumNameLength));
    query.bindValue(QStringLiteral(":description"),
                    shortened(description.trimmed(), maximumDescriptionLength));

    if (!query.exec() || !query.next()) {
        m_error = query.lastError().text();
        return -1;
    }

    return query.value(0).toInt();
}

bool dbWorker::removeServiceGroup(int groupId)
{
    m_error.clear();

    if (groupId <= 0)
        return false;
    if (!ensureOpen())
        return false;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral("DELETE FROM service_group WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), groupId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }

    return true;
}

bool dbWorker::addServiceToGroup(int groupId, const QString &unitName)
{
    m_error.clear();

    if (groupId <= 0 || unitName.trimmed().isEmpty())
        return false;
    if (!ensureOpen())
        return false;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO service_group_member (group_id, service_system_name) "
        "VALUES (:group_id, :unit_name) "
        "ON CONFLICT (group_id, service_system_name) DO NOTHING"));
    query.bindValue(QStringLiteral(":group_id"), groupId);
    query.bindValue(QStringLiteral(":unit_name"),
                    shortened(unitName.trimmed(), maximumUnitNameLength));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }

    return true;
}

bool dbWorker::removeServiceFromGroup(int groupId, const QString &unitName)
{
    m_error.clear();

    if (groupId <= 0 || unitName.trimmed().isEmpty())
        return false;
    if (!ensureOpen())
        return false;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "DELETE FROM service_group_member "
        "WHERE group_id = :group_id AND service_system_name = :unit_name"));
    query.bindValue(QStringLiteral(":group_id"), groupId);
    query.bindValue(QStringLiteral(":unit_name"),
                    shortened(unitName.trimmed(), maximumUnitNameLength));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return false;
    }

    return true;
}

QStringList dbWorker::loadServiceGroupMembers(int groupId)
{
    QStringList members;
    m_error.clear();

    if (groupId <= 0)
        return members;
    if (!ensureOpen())
        return members;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT service_system_name "
        "FROM service_group_member "
        "WHERE group_id = :group_id "
        "ORDER BY service_system_name ASC"));
    query.bindValue(QStringLiteral(":group_id"), groupId);

    if (!query.exec()) {
        m_error = query.lastError().text();
        return members;
    }

    while (query.next())
        members.append(query.value(0).toString());

    return members;
}

QVariantList dbWorker::loadGroupsForService(const QString &unitName)
{
    QVariantList result;
    m_error.clear();

    if (unitName.trimmed().isEmpty())
        return result;
    if (!ensureOpen())
        return result;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT g.id, g.name, "
        "       EXISTS(SELECT 1 FROM service_group_member m "
        "              WHERE m.group_id = g.id AND m.service_system_name = :unit_name) AS is_member "
        "FROM service_group g "
        "ORDER BY g.name ASC, g.id ASC"));
    query.bindValue(QStringLiteral(":unit_name"),
                    shortened(unitName.trimmed(), maximumUnitNameLength));

    if (!query.exec()) {
        m_error = query.lastError().text();
        return result;
    }

    while (query.next()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), query.value(0).toInt());
        map.insert(QStringLiteral("name"), query.value(1).toString());
        map.insert(QStringLiteral("isMember"), query.value(2).toBool());
        result.append(map);
    }

    return result;
}
