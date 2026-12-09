#include "databasemigrator.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include "databasetransaction.h"
#include "databasesession.h"

namespace {

QString errorText(const QString &context, const QSqlError &error)
{
    return context + QLatin1String(": ") + error.text();
}

QString quoted(const QString &value)
{
    // Имена последовательностей/триггеров — константы внутри этого класса;
    // кавычки защищают запрос от случайных изменений в будущем.
    QString escaped = value;
    escaped.replace(QLatin1Char('\''), QLatin1String("''"));
    return escaped;
}

} // namespace

DatabaseMigrator::DatabaseMigrator(DatabaseSession &session, bool autoMigrate)
    : m_session(session)
    , m_autoMigrate(autoMigrate)
{
}

bool DatabaseMigrator::verifyTables()
{
    QSqlQuery check(m_session.database());
    if (!check.exec(QStringLiteral(
            "SELECT to_regclass('daemon') IS NOT NULL, "
            "       to_regclass('daemon_status_change') IS NOT NULL"))) {
        m_lastError = errorText(QStringLiteral("Не удалось проверить схему БД"),
                                check.lastError());
        return false;
    }

    if (!check.next()) {
        m_lastError = QStringLiteral(
            "Не удалось проверить схему БД: запрос не вернул результат.");
        return false;
    }

    if (!check.value(0).toBool() || !check.value(1).toBool()) {
        m_lastError = QString(
            "В базе %1 не найдены таблицы DAEMON и DAEMON_STATUS_CHANGE. "
            "Создайте схему из db_shema/ddl.txt.")
            .arg(m_session.database().databaseName());
        return false;
    }
    return true;
}

bool DatabaseMigrator::migrate()
{
    m_lastError.clear();
    m_warnings.clear();

    if (!verifyTables())
        return false;

    if (!m_autoMigrate)
        return true;

    QStringList problems;
    ensureNullableImageColumn(problems);
    ensureServiceColumns(problems);
    ensureUniqueSystemNameIndex(problems);
    ensureHistoryTimestamp(problems);
    ensureHistoryIdGenerator(problems);
    ensureDaemonIdGenerator(problems);
    ensureScriptTables(problems);
    ensureScriptGroupIdGenerator(problems);
    ensureScriptIdGenerator(problems);
    ensureContainerTable(problems);
    ensureContainerScriptGroupTable(problems);
    ensureContainerScriptLinkTable(problems);

    if (!problems.isEmpty()) {
        m_lastError = QStringLiteral("Схема БД подготовлена не полностью: %1")
                          .arg(problems.join(QStringLiteral("; ")));
    }
    return true;
}

bool DatabaseMigrator::verifyWritableSchema()
{
    m_lastError.clear();

    QSqlDatabase &db = m_session.database();
    DatabaseTransaction transaction(db);
    if (!transaction.begin()) {
        m_lastError = errorText(QStringLiteral("Не удалось начать проверочную транзакцию"),
                                db.lastError());
        return false;
    }

    const QString probeName = QStringLiteral("__devops_probe_%1__.service")
                                  .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));

    QSqlQuery service(db);
    service.prepare(QStringLiteral(
        "INSERT INTO DAEMON (System_name, Name, Status) "
        "VALUES (:system_name, :name, :status)"));
    service.bindValue(QStringLiteral(":system_name"), probeName);
    service.bindValue(QStringLiteral(":name"), QStringLiteral("schema probe"));
    service.bindValue(QStringLiteral(":status"), QStringLiteral("inactive"));

    if (!service.exec()) {
        m_lastError = QStringLiteral("Не удалось записать данные в БД %1: %2")
                          .arg(db.databaseName(), service.lastError().text());
        transaction.rollback();
        return false;
    }

    QSqlQuery change(db);
    change.prepare(QStringLiteral(
        "INSERT INTO DAEMON_STATUS_CHANGE "
        "(New_status, Previos_status, Time_change, DEMON_DEMON_ID) "
        "SELECT 'inactive', 'unknown', CURRENT_TIMESTAMP, DEMON_ID "
        "FROM DAEMON WHERE System_name = :system_name"));
    change.bindValue(QStringLiteral(":system_name"), probeName);

    if (!change.exec()) {
        m_lastError = QStringLiteral("Не удалось записать историю в БД %1: %2")
                          .arg(db.databaseName(), change.lastError().text());
        transaction.rollback();
        return false;
    }

    // Проверочные строки не должны остаться в базе.
    transaction.rollback();
    return true;
}

QString DatabaseMigrator::lastError() const
{
    return m_lastError;
}

QStringList DatabaseMigrator::warnings() const
{
    return m_warnings;
}

void DatabaseMigrator::ensureNullableImageColumn(QStringList &problems)
{
    QSqlQuery column(m_session.database());
    if (!column.exec(QStringLiteral(
            "SELECT is_nullable FROM information_schema.columns "
            "WHERE table_schema = ANY (current_schemas(false)) "
            "  AND table_name = 'daemon' "
            "  AND column_name = 'image_image_id'"))) {
        problems.append(column.lastError().text());
        return;
    }

    if (column.next()
        && column.value(0).toString().compare(QLatin1String("NO"),
                                              Qt::CaseInsensitive) == 0) {
        execute(QStringLiteral(
                    "ALTER TABLE DAEMON ALTER COLUMN IMAGE_Image_ID DROP NOT NULL"),
                &problems);
    }
}

void DatabaseMigrator::ensureServiceColumns(QStringList &problems)
{
    execute(QStringLiteral(
                "ALTER TABLE DAEMON ADD COLUMN IF NOT EXISTS Load_state VARCHAR(32)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE DAEMON ADD COLUMN IF NOT EXISTS Unit_file_state VARCHAR(32)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE DAEMON ADD COLUMN IF NOT EXISTS Main_pid INTEGER"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE DAEMON ADD COLUMN IF NOT EXISTS Updated_at TIMESTAMP"),
            &problems);
}

void DatabaseMigrator::ensureUniqueSystemNameIndex(QStringList &problems)
{
    execute(QStringLiteral(
                "CREATE UNIQUE INDEX IF NOT EXISTS DAEMON_SYSTEM_NAME_IDX "
                "ON DAEMON (System_name)"),
            &problems);
}

void DatabaseMigrator::ensureHistoryTimestamp(QStringList &problems)
{
    QSqlQuery column(m_session.database());
    if (!column.exec(QStringLiteral(
            "SELECT data_type FROM information_schema.columns "
            "WHERE table_schema = ANY (current_schemas(false)) "
            "  AND table_name = 'daemon_status_change' "
            "  AND column_name = 'time_change'"))) {
        problems.append(column.lastError().text());
        return;
    }

    if (column.next()
        && column.value(0).toString().compare(QLatin1String("date"),
                                              Qt::CaseInsensitive) == 0) {
        execute(QStringLiteral(
                    "ALTER TABLE DAEMON_STATUS_CHANGE "
                    "ALTER COLUMN Time_change TYPE TIMESTAMP WITHOUT TIME ZONE "
                    "USING Time_change::timestamp"),
                &problems);
    }
}

void DatabaseMigrator::ensureHistoryIdGenerator(QStringList &problems)
{
    const QString sequence = QStringLiteral("daemon_status_change_id_seq");
    if (!sequenceExists(sequence)) {
        execute(QStringLiteral("CREATE SEQUENCE IF NOT EXISTS "
                               "DAEMON_STATUS_CHANGE_ID_SEQ START WITH 1"),
                &problems);
    }

    const QString trigger = QStringLiteral("daemon_status_change_id_trg");
    if (!triggerExists(trigger, QStringLiteral("daemon_status_change"))) {
        execute(QStringLiteral(
                    "CREATE OR REPLACE FUNCTION fn_daemon_status_change_id() "
                    "RETURNS TRIGGER AS $$ "
                    "BEGIN "
                    "    IF NEW.ID IS NULL THEN "
                    "        NEW.ID := nextval('daemon_status_change_id_seq'); "
                    "    END IF; "
                    "    RETURN NEW; "
                    "END; "
                    "$$ LANGUAGE plpgsql"),
                &problems);
        execute(QStringLiteral(
                    "DROP TRIGGER IF EXISTS DAEMON_STATUS_CHANGE_ID_TRG "
                    "ON DAEMON_STATUS_CHANGE"),
                &problems);
        execute(QStringLiteral(
                    "CREATE TRIGGER DAEMON_STATUS_CHANGE_ID_TRG "
                    "BEFORE INSERT ON DAEMON_STATUS_CHANGE "
                    "FOR EACH ROW EXECUTE FUNCTION fn_daemon_status_change_id()"),
                &problems);
    }

    synchronizeSequence(sequence, QStringLiteral("DAEMON_STATUS_CHANGE"),
                        QStringLiteral("ID"), problems);
}

void DatabaseMigrator::ensureDaemonIdGenerator(QStringList &problems)
{
    const QString sequence = QStringLiteral("daemon_demon_id_seq");
    if (!sequenceExists(sequence)) {
        execute(QStringLiteral("CREATE SEQUENCE IF NOT EXISTS "
                               "DAEMON_DEMON_ID_SEQ START WITH 1"),
                &problems);
    }

    const QString trigger = QStringLiteral("daemon_demon_id_trg");
    if (!triggerExists(trigger, QStringLiteral("daemon"))) {
        execute(QStringLiteral(
                    "CREATE OR REPLACE FUNCTION fn_daemon_id() "
                    "RETURNS TRIGGER AS $$ "
                    "BEGIN "
                    "    IF NEW.DEMON_ID IS NULL THEN "
                    "        NEW.DEMON_ID := nextval('daemon_demon_id_seq'); "
                    "    END IF; "
                    "    RETURN NEW; "
                    "END; "
                    "$$ LANGUAGE plpgsql"),
                &problems);
        execute(QStringLiteral(
                    "DROP TRIGGER IF EXISTS DAEMON_DEMON_ID_TRG ON DAEMON"),
                &problems);
        execute(QStringLiteral(
                    "CREATE TRIGGER DAEMON_DEMON_ID_TRG "
                    "BEFORE INSERT ON DAEMON "
                    "FOR EACH ROW EXECUTE FUNCTION fn_daemon_id()"),
                &problems);
    }

    synchronizeSequence(sequence, QStringLiteral("DAEMON"),
                        QStringLiteral("DEMON_ID"), problems);
}

void DatabaseMigrator::ensureScriptTables(QStringList &problems)
{
    // Группа bash-скриптов: название и рабочий каталог запуска.
    execute(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS SCRIPT_GROUP ("
                "GROUP_ID INTEGER NOT NULL PRIMARY KEY, "
                "Name VARCHAR(500) NOT NULL, "
                "Work_directory VARCHAR(2000), "
                "Description VARCHAR(1000), "
                "Created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
            &problems);

    // Скрипт входит в группу; в BASH_SCRIPT хранится только путь к файлу.
    execute(QStringLiteral(
                "ALTER TABLE BASH_SCRIPT ADD COLUMN IF NOT EXISTS GROUP_ID INTEGER"),
            &problems);

    // Ограничение добавляется один раз, иначе повторный ALTER давал бы
    // предупреждение на каждом подключении.
    execute(QStringLiteral(
                "DO $$ BEGIN "
                "IF NOT EXISTS (SELECT 1 FROM pg_constraint "
                "               WHERE conname = 'bash_script_group_fk') THEN "
                "    ALTER TABLE BASH_SCRIPT ADD CONSTRAINT BASH_SCRIPT_GROUP_FK "
                "    FOREIGN KEY (GROUP_ID) REFERENCES SCRIPT_GROUP (GROUP_ID); "
                "END IF; "
                "END $$"),
            &problems);

    execute(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS BASH_SCRIPT_GROUP_IDX "
                "ON BASH_SCRIPT (GROUP_ID)"),
            &problems);
}

void DatabaseMigrator::ensureScriptGroupIdGenerator(QStringList &problems)
{
    const QString sequence = QStringLiteral("script_group_id_seq");
    if (!sequenceExists(sequence)) {
        execute(QStringLiteral("CREATE SEQUENCE IF NOT EXISTS "
                               "SCRIPT_GROUP_ID_SEQ START WITH 1"),
                &problems);
    }

    // Вставка группы не передаёт GROUP_ID: ключ подставляет триггер.
    const QString trigger = QStringLiteral("script_group_id_trg");
    if (!triggerExists(trigger, QStringLiteral("script_group"))) {
        execute(QStringLiteral(
                    "CREATE OR REPLACE FUNCTION fn_script_group_id() "
                    "RETURNS TRIGGER AS $$ "
                    "BEGIN "
                    "    IF NEW.GROUP_ID IS NULL THEN "
                    "        NEW.GROUP_ID := nextval('script_group_id_seq'); "
                    "    END IF; "
                    "    RETURN NEW; "
                    "END; "
                    "$$ LANGUAGE plpgsql"),
                &problems);
        execute(QStringLiteral(
                    "DROP TRIGGER IF EXISTS SCRIPT_GROUP_ID_TRG ON SCRIPT_GROUP"),
                &problems);
        execute(QStringLiteral(
                    "CREATE TRIGGER SCRIPT_GROUP_ID_TRG "
                    "BEFORE INSERT ON SCRIPT_GROUP "
                    "FOR EACH ROW EXECUTE FUNCTION fn_script_group_id()"),
                &problems);
    }

    synchronizeSequence(sequence, QStringLiteral("SCRIPT_GROUP"),
                        QStringLiteral("GROUP_ID"), problems);
}

void DatabaseMigrator::ensureScriptIdGenerator(QStringList &problems)
{
    const QString sequence = QStringLiteral("bash_script_id_seq");
    if (!sequenceExists(sequence)) {
        execute(QStringLiteral("CREATE SEQUENCE IF NOT EXISTS "
                               "BASH_SCRIPT_ID_SEQ START WITH 1"),
                &problems);
    }

    const QString trigger = QStringLiteral("bash_script_id_trg");
    if (!triggerExists(trigger, QStringLiteral("bash_script"))) {
        execute(QStringLiteral(
                    "CREATE OR REPLACE FUNCTION fn_bash_script_id() "
                    "RETURNS TRIGGER AS $$ "
                    "BEGIN "
                    "    IF NEW.BASH_SCRIPT_ID IS NULL THEN "
                    "        NEW.BASH_SCRIPT_ID := nextval('bash_script_id_seq'); "
                    "    END IF; "
                    "    RETURN NEW; "
                    "END; "
                    "$$ LANGUAGE plpgsql"),
                &problems);
        execute(QStringLiteral(
                    "DROP TRIGGER IF EXISTS BASH_SCRIPT_ID_TRG ON BASH_SCRIPT"),
                &problems);
        execute(QStringLiteral(
                    "CREATE TRIGGER BASH_SCRIPT_ID_TRG "
                    "BEFORE INSERT ON BASH_SCRIPT "
                    "FOR EACH ROW EXECUTE FUNCTION fn_bash_script_id()"),
                &problems);
    }

    synchronizeSequence(sequence, QStringLiteral("BASH_SCRIPT"),
                        QStringLiteral("BASH_SCRIPT_ID"), problems);
}

void DatabaseMigrator::ensureContainerTable(QStringList &problems)
{
    // Контейнеры Docker и Podman: идентификатор, название, образ, состояние.
    execute(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS CONTAINER ("
                "ID INTEGER NOT NULL PRIMARY KEY, "
                "Container_id VARCHAR(500) NOT NULL UNIQUE, "
                "Name VARCHAR(500) NOT NULL, "
                "Image VARCHAR(1000), "
                "Engine VARCHAR(32), "
                "State VARCHAR(64), "
                "Status VARCHAR(200), "
                "Created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP)"),
            &problems);

    // Таблица могла существовать ранее (например, из db_shema/ddl.txt или
    // старой миграции 003): CREATE TABLE IF NOT EXISTS НЕ добавит недостающие
    // столбцы. Без этого INSERT ... (Container_id, Name, Image, Engine, State,
    // Status) падает с 42703: column "image" does not exist.
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS ID INTEGER"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS Container_id VARCHAR(500)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS Name VARCHAR(500)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS Image VARCHAR(1000)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS Engine VARCHAR(32)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS State VARCHAR(64)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS Status VARCHAR(200)"),
            &problems);
    execute(QStringLiteral(
                "ALTER TABLE CONTAINER ADD COLUMN IF NOT EXISTS Created_at "
                "TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP"),
            &problems);

    // Старая схема db_shema/ddl.txt требовала IMAGE_Image_ID NOT NULL,
    // а вставка контейнеров его не заполняет.
    execute(QStringLiteral(
                "DO $outer$ BEGIN "
                "IF EXISTS (SELECT 1 FROM information_schema.columns "
                "           WHERE table_schema = ANY (current_schemas(false)) "
                "             AND table_name = 'container' "
                "             AND column_name = 'image_image_id') THEN "
                "    ALTER TABLE CONTAINER ALTER COLUMN IMAGE_Image_ID DROP NOT NULL; "
                "END IF; "
                "END $outer$"),
            &problems);

    execute(QStringLiteral(
                "CREATE SEQUENCE IF NOT EXISTS CONTAINER_ID_SEQ START WITH 1"),
            &problems);

    execute(QStringLiteral(
                "CREATE OR REPLACE FUNCTION fn_container_id() "
                "RETURNS TRIGGER AS $$ "
                "BEGIN "
                "    IF NEW.ID IS NULL THEN "
                "        NEW.ID := nextval('container_id_seq'); "
                "    END IF; "
                "    RETURN NEW; "
                "END; "
                "$$ LANGUAGE plpgsql"),
            &problems);

    // Триггеры не хранятся в pg_constraint: проверка по conname всегда
    // ложна. Создаём идемпотентно через DROP TRIGGER IF EXISTS.
    execute(QStringLiteral(
                "DROP TRIGGER IF EXISTS CONTAINER_ID_TRG ON CONTAINER"),
            &problems);
    execute(QStringLiteral(
                "CREATE TRIGGER CONTAINER_ID_TRG "
                "BEFORE INSERT ON CONTAINER "
                "FOR EACH ROW EXECUTE FUNCTION fn_container_id()"),
            &problems);

    execute(QStringLiteral(
                "SELECT setval('container_id_seq', "
                "COALESCE((SELECT MAX(ID) FROM CONTAINER), 0) + 1, "
                "false)"),
            &problems);

    // ON CONFLICT (Container_id) для syncContainers требует уникальности.
    execute(QStringLiteral(
                "CREATE UNIQUE INDEX IF NOT EXISTS CONTAINER_CONTAINER_ID_UX "
                "ON CONTAINER (Container_id)"),
            &problems);

    execute(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS CONTAINER_ENGINE_IDX "
                "ON CONTAINER (Engine)"),
            &problems);

    execute(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS CONTAINER_STATE_IDX "
                "ON CONTAINER (State)"),
            &problems);
}

void DatabaseMigrator::ensureContainerScriptGroupTable(QStringList &problems)
{
    // Привязка групп bash-скриптов к контейнерам. Соответствует идее
    // CONTAINER_SCRIPT из db_shema/ddl.txt, но связывает CONTAINER.Container_id
    // с SCRIPT_GROUP.GROUP_ID.
    execute(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS CONTAINER_SCRIPT_GROUP ("
                "CONTAINER_Container_id VARCHAR(500) NOT NULL, "
                "GROUP_ID INTEGER NOT NULL, "
                "Created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP, "
                "PRIMARY KEY (CONTAINER_Container_id, GROUP_ID))"),
            &problems);

    execute(QStringLiteral(
                "DO $$ BEGIN "
                "IF NOT EXISTS (SELECT 1 FROM pg_constraint "
                "               WHERE conname = 'container_script_group_container_fk') THEN "
                "    ALTER TABLE CONTAINER_SCRIPT_GROUP "
                "    ADD CONSTRAINT CONTAINER_SCRIPT_GROUP_CONTAINER_FK "
                "    FOREIGN KEY (CONTAINER_Container_id) "
                "    REFERENCES CONTAINER (Container_id) ON DELETE CASCADE; "
                "END IF; "
                "END $$"),
            &problems);

    execute(QStringLiteral(
                "DO $$ BEGIN "
                "IF NOT EXISTS (SELECT 1 FROM pg_constraint "
                "               WHERE conname = 'container_script_group_group_fk') THEN "
                "    ALTER TABLE CONTAINER_SCRIPT_GROUP "
                "    ADD CONSTRAINT CONTAINER_SCRIPT_GROUP_GROUP_FK "
                "    FOREIGN KEY (GROUP_ID) "
                "    REFERENCES SCRIPT_GROUP (GROUP_ID) ON DELETE CASCADE; "
                "END IF; "
                "END $$"),
            &problems);

    execute(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS CONTAINER_SCRIPT_GROUP_GROUP_IDX "
                "ON CONTAINER_SCRIPT_GROUP (GROUP_ID)"),
            &problems);
}

void DatabaseMigrator::ensureContainerScriptLinkTable(QStringList &problems)
{
    // Привязка ОТДЕЛЬНОГО bash-скрипта к контейнеру.
    // Container_script_path — путь внутри контейнера, где скрипт хранится и запускается.
    // Отдельно от CONTAINER_SCRIPT_GROUP (привязка целых групп).
    execute(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS CONTAINER_SCRIPT_LINK ("
                "CONTAINER_Container_id VARCHAR(500) NOT NULL, "
                "BASH_SCRIPT_BASH_SCRIPT_ID INTEGER NOT NULL, "
                "Container_script_path VARCHAR(2000) NOT NULL, "
                "Created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP, "
                "PRIMARY KEY (CONTAINER_Container_id, BASH_SCRIPT_BASH_SCRIPT_ID))"),
            &problems);

    execute(QStringLiteral(
                "DO $$ BEGIN "
                "IF NOT EXISTS (SELECT 1 FROM pg_constraint "
                "               WHERE conname = 'container_script_link_container_fk') THEN "
                "    ALTER TABLE CONTAINER_SCRIPT_LINK "
                "    ADD CONSTRAINT CONTAINER_SCRIPT_LINK_CONTAINER_FK "
                "    FOREIGN KEY (CONTAINER_Container_id) "
                "    REFERENCES CONTAINER (Container_id) ON DELETE CASCADE; "
                "END IF; "
                "END $$"),
            &problems);

    execute(QStringLiteral(
                "DO $$ BEGIN "
                "IF NOT EXISTS (SELECT 1 FROM pg_constraint "
                "               WHERE conname = 'container_script_link_script_fk') THEN "
                "    ALTER TABLE CONTAINER_SCRIPT_LINK "
                "    ADD CONSTRAINT CONTAINER_SCRIPT_LINK_SCRIPT_FK "
                "    FOREIGN KEY (BASH_SCRIPT_BASH_SCRIPT_ID) "
                "    REFERENCES BASH_SCRIPT (BASH_SCRIPT_ID) ON DELETE CASCADE; "
                "END IF; "
                "END $$"),
            &problems);

    execute(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS CONTAINER_SCRIPT_LINK_SCRIPT_IDX "
                "ON CONTAINER_SCRIPT_LINK (BASH_SCRIPT_BASH_SCRIPT_ID)"),
            &problems);
}

void DatabaseMigrator::synchronizeSequence(const QString &sequence,
                                           const QString &table,
                                           const QString &column,
                                           QStringList &problems)
{
    execute(QStringLiteral(
                "SELECT setval('%1', "
                "GREATEST(COALESCE((SELECT MAX(%2) FROM %3), 0), 1)::bigint, "
                "COALESCE((SELECT MAX(%2) FROM %3), 0) > 0)")
                .arg(quoted(sequence), column, table),
            &problems);
}

bool DatabaseMigrator::execute(const QString &sql, QStringList *problems)
{
    QSqlQuery query(m_session.database());
    if (query.exec(sql))
        return true;

    const QString problem = query.lastError().text();
    if (problems)
        problems->append(problem);
    m_warnings.append(problem);
    return false;
}

bool DatabaseMigrator::sequenceExists(const QString &name)
{
    QSqlQuery query(m_session.database());
    if (!query.exec(QStringLiteral("SELECT to_regclass('%1') IS NOT NULL")
                        .arg(quoted(name)))) {
        return false;
    }
    return query.next() && query.value(0).toBool();
}

bool DatabaseMigrator::triggerExists(const QString &triggerName,
                                     const QString &tableName)
{
    QSqlQuery query(m_session.database());
    if (!query.exec(QStringLiteral(
            "SELECT COUNT(*) FROM information_schema.triggers "
            "WHERE trigger_schema = ANY (current_schemas(false)) "
            "  AND event_object_table = '%1' "
            "  AND trigger_name = '%2'")
            .arg(quoted(tableName), quoted(triggerName)))) {
        return false;
    }
    return query.next() && query.value(0).toInt() > 0;
}
