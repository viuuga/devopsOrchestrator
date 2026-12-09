#include "dbworker.h"

#include <QDateTime>
#include <QHash>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTime>
#include <QVariantMap>

#include "data/databasemigrator.h"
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

bool dbWorker::open(const QString &host, int port, const QString &databaseName,
                    const QString &user, const QString &password,
                    int connectTimeoutMs)
{
    close();
    setError(QString());

    m_session = std::make_unique<DatabaseSession>();
    const bool opened = m_session->open(host, port, databaseName, user, password,
                                        connectTimeoutMs);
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
    m_schemaPrepared = false;
    if (m_session) {
        m_session->close();
        m_session.reset();
    }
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
    setError(QStringLiteral("Нет подключения к PostgreSQL."));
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

QVector<ServiceState> dbWorker::loadDaemons()
{
    QVector<ServiceState> services;
    m_error.clear();

    if (!ensureOpen()) {
        services.clear();
        return services;
    }

    QSqlQuery query(m_session->database());
    const bool extended = query.exec(QStringLiteral(
        "SELECT System_name, Name, Status, Load_state, Unit_file_state, Main_pid "
        "FROM DAEMON WHERE System_name IS NOT NULL ORDER BY System_name"));

    if (!extended) {
        // Совместимость со схемой без дополнительных полей.
        QSqlQuery base(m_session->database());
        if (!base.exec(QStringLiteral(
                "SELECT System_name, Name, Status FROM DAEMON "
                "WHERE System_name IS NOT NULL ORDER BY System_name"))) {
            m_error = base.lastError().text();
            return services;
        }
        while (base.next()) {
            services.append(serviceFromDatabase(base.value(0).toString(),
                                                base.value(1).toString(),
                                                base.value(2).toString(),
                                                QString(), QString(), 0));
        }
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
            "SELECT System_name, Status FROM DAEMON WHERE System_name IS NOT NULL"))) {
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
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
    update.prepare(QStringLiteral(
        "UPDATE DAEMON SET Name = :name, Status = :status, "
        "Load_state = :load_state, Unit_file_state = :unit_file_state, "
        "Main_pid = :main_pid, Updated_at = CURRENT_TIMESTAMP "
        "WHERE System_name = :system_name"));

    QSqlQuery insert(db);
    insert.prepare(QStringLiteral(
        "INSERT INTO DAEMON "
        "(System_name, Name, Status, Load_state, Unit_file_state, Main_pid, Updated_at) "
        "VALUES (:system_name, :name, :status, :load_state, :unit_file_state, "
        "        :main_pid, CURRENT_TIMESTAMP)"));

    QSqlQuery idQuery(db);
    idQuery.prepare(QStringLiteral(
        "SELECT DEMON_ID FROM DAEMON WHERE System_name = :system_name "
        "ORDER BY DEMON_ID LIMIT 1"));

    QSqlQuery change(db);
    change.prepare(QStringLiteral(
        "INSERT INTO DAEMON_STATUS_CHANGE "
        "(New_status, Previos_status, Time_change, DEMON_DEMON_ID) "
        "VALUES (:new_status, :previous_status, CURRENT_TIMESTAMP, :demon_id)"));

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
                // Строку мог создать другой писатель между UPDATE и INSERT.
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

        // Первичное появление службы в БД не считается переходом статуса.
        if (previousStatus.isEmpty() || previousStatus == status)
            continue;

        idQuery.bindValue(QStringLiteral(":system_name"), systemName);
        if (!idQuery.exec())
            return fail(idQuery);

        if (!idQuery.next()) {
            m_error = QStringLiteral("Служба %1 отсутствует в таблице DAEMON.")
                          .arg(systemName);
            transaction.rollback();
            return false;
        }

        const QVariant demonId = idQuery.value(0);

        change.bindValue(QStringLiteral(":new_status"), status);
        change.bindValue(QStringLiteral(":previous_status"), previousStatus);
        change.bindValue(QStringLiteral(":demon_id"), demonId);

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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
        return result;
    }
    if (unitName.isEmpty())
        return result;

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "SELECT c.Previos_status, c.New_status, c.Time_change "
        "FROM DAEMON_STATUS_CHANGE c "
        "JOIN DAEMON d ON d.DEMON_ID = c.DEMON_DEMON_ID "
        "WHERE d.System_name = :system_name "
        "ORDER BY c.Time_change DESC, c.ID DESC LIMIT :limit"));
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
            "SELECT GROUP_ID, Name, Work_directory, Description "
            "FROM SCRIPT_GROUP ORDER BY Name"))) {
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
        "SELECT BASH_SCRIPT_ID, GROUP_ID, File_path, name, Description "
        "FROM BASH_SCRIPT WHERE GROUP_ID = :group_id OR :group_id <= 0 "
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
        return 0;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO SCRIPT_GROUP (Name, Work_directory, Description) "
        "VALUES (:name, :work_directory, :description) "
        "RETURNING GROUP_ID"));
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
        return 0;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO BASH_SCRIPT (GROUP_ID, File_path, name, Description) "
        "VALUES (:group_id, :file_path, :name, :description) "
        "RETURNING BASH_SCRIPT_ID"));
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
        return false;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral("DELETE FROM BASH_SCRIPT WHERE BASH_SCRIPT_ID = :id"));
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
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
    scripts.prepare(QStringLiteral("DELETE FROM BASH_SCRIPT WHERE GROUP_ID = :group_id"));
    scripts.bindValue(QStringLiteral(":group_id"), groupId);
    if (!scripts.exec()) {
        m_error = scripts.lastError().text();
        transaction.rollback();
        return false;
    }

    QSqlQuery group(db);
    group.prepare(QStringLiteral("DELETE FROM SCRIPT_GROUP WHERE GROUP_ID = :group_id"));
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
            "SELECT Container_id, Name, Image, Engine, State, Status "
            "FROM CONTAINER ORDER BY Engine, Name"))) {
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
        return false;
    }

    QSqlDatabase &db = m_session->database();
    DatabaseTransaction transaction(db);
    if (!transaction.begin()) {
        m_error = QStringLiteral("Не удалось начать транзакцию: %1")
                      .arg(transaction.lastError());
        return false;
    }

    // UPSERT по Container_id: не стираем привязки к скриптам/группам при опросе.
    QSqlQuery insert(db);
    if (!insert.prepare(QStringLiteral(
            "INSERT INTO CONTAINER "
            "(Container_id, Name, Image, Engine, State, Status) "
            "VALUES (:container_id, :name, :image, :engine, :state, :status) "
            "ON CONFLICT (Container_id) DO UPDATE SET "
            "Name = EXCLUDED.Name, "
            "Image = EXCLUDED.Image, "
            "Engine = EXCLUDED.Engine, "
            "State = EXCLUDED.State, "
            "Status = EXCLUDED.Status"))) {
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

    // Удалить контейнеры, исчезнувшие из docker/podman; привязки каскадно.
    QSqlQuery remove(db);
    if (containers.isEmpty()) {
        if (!remove.exec(QStringLiteral("DELETE FROM CONTAINER"))) {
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
                "DELETE FROM CONTAINER WHERE Container_id NOT IN (%1)")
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
        return false;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "INSERT INTO CONTAINER_SCRIPT_GROUP (CONTAINER_Container_id, GROUP_ID) "
        "VALUES (:container_id, :group_id) "
        "ON CONFLICT (CONTAINER_Container_id, GROUP_ID) DO NOTHING"));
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
        m_error = QStringLiteral("Нет подключения к PostgreSQL.");
        return false;
    }

    QSqlQuery query(m_session->database());
    query.prepare(QStringLiteral(
        "DELETE FROM CONTAINER_SCRIPT_GROUP "
        "WHERE CONTAINER_Container_id = :container_id AND GROUP_ID = :group_id"));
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
        "SELECT g.GROUP_ID, g.Name, g.Work_directory, g.Description "
        "FROM SCRIPT_GROUP g "
        "JOIN CONTAINER_SCRIPT_GROUP c ON c.GROUP_ID = g.GROUP_ID "
        "WHERE c.CONTAINER_Container_id = :container_id "
        "ORDER BY g.Name"));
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
        "INSERT INTO CONTAINER_SCRIPT_LINK "
        "(CONTAINER_Container_id, BASH_SCRIPT_BASH_SCRIPT_ID, Container_script_path) "
        "VALUES (:container_id, :script_id, :container_script_path) "
        "ON CONFLICT (CONTAINER_Container_id, BASH_SCRIPT_BASH_SCRIPT_ID) "
        "DO UPDATE SET Container_script_path = EXCLUDED.Container_script_path"));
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
        "DELETE FROM CONTAINER_SCRIPT_LINK "
        "WHERE CONTAINER_Container_id = :container_id "
        "  AND BASH_SCRIPT_BASH_SCRIPT_ID = :script_id"));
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
        "UPDATE CONTAINER_SCRIPT_LINK SET Container_script_path = :container_script_path "
        "WHERE CONTAINER_Container_id = :container_id "
        "  AND BASH_SCRIPT_BASH_SCRIPT_ID = :script_id"));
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
        "SELECT s.BASH_SCRIPT_ID, s.name, s.File_path, s.Description, s.GROUP_ID, "
        "       l.Container_script_path "
        "FROM CONTAINER_SCRIPT_LINK l "
        "JOIN BASH_SCRIPT s ON s.BASH_SCRIPT_ID = l.BASH_SCRIPT_BASH_SCRIPT_ID "
        "WHERE l.CONTAINER_Container_id = :container_id "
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

bool dbWorker::prepareSchema(bool autoMigrate)
{
    if (m_schemaPrepared)
        return true;

    if (!ensureOpen())
        return false;

    DatabaseMigrator migrator(*m_session, autoMigrate);
    if (!migrator.verifyTables()) {
        setError(migrator.lastError());
        return false;
    }

    if (autoMigrate) {
        if (!migrator.migrate()) {
            setError(migrator.lastError());
            return false;
        }
        if (!migrator.verifyWritableSchema()) {
            setError(migrator.lastError());
            return false;
        }
    }

    setWarning(migrator.warnings().join(QStringLiteral("; ")));
    m_schemaPrepared = true;
    return true;
}
