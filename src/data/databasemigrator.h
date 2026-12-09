#pragma once

#include <QString>
#include <QStringList>

class DatabaseSession;

// Миграция и проверка существующей схемы (таблицы DAEMON / DAEMON_STATUS_CHANGE
// из db_shema/ddl.txt). Класс не создаёт таблицы с нуля — схема должна быть
// применена вручную (pgAdmin / ddl.txt). Мигратор только уточняет схему под
// требования текущего этапа.
//
// Каждый метод работает с соединением сессии; вызывать только из потока,
// которому принадлежит сессия.
class DatabaseMigrator {
public:
    DatabaseMigrator(DatabaseSession &session, bool autoMigrate);

    // Наличие обязательных таблиц.
    bool verifyTables();

    // Авто-уточнение схемы (только при autoMigrate == true):
    //   * IMAGE_Image_ID -> NULLABLE
    //   * Load_state, Unit_file_state, Main_pid, Updated_at
    //   * уникальный индекс DAEMON(System_name)
    //   * Time_change -> TIMESTAMP
    //   * генераторы ID и триггеры для DAEMON / DAEMON_STATUS_CHANGE
    // Возвращает true, даже если часть уточнений дала предупреждения.
    bool migrate();

    // Проверочная запись в DAEMON / DAEMON_STATUS_CHANGE с откатом транзакции.
    bool verifyWritableSchema();

    QString lastError() const;
    QStringList warnings() const;

private:
    bool execute(const QString &sql, QStringList *problems = nullptr);
    bool sequenceExists(const QString &name);
    bool triggerExists(const QString &triggerName, const QString &tableName);

    void ensureNullableImageColumn(QStringList &problems);
    void ensureServiceColumns(QStringList &problems);
    void ensureUniqueSystemNameIndex(QStringList &problems);
    void ensureHistoryTimestamp(QStringList &problems);
    void ensureHistoryIdGenerator(QStringList &problems);
    void ensureDaemonIdGenerator(QStringList &problems);
    void ensureScriptTables(QStringList &problems);
    void ensureScriptGroupIdGenerator(QStringList &problems);
    void ensureScriptIdGenerator(QStringList &problems);
    void ensureContainerTable(QStringList &problems);
    void ensureContainerScriptGroupTable(QStringList &problems);
    void ensureContainerScriptLinkTable(QStringList &problems);
    void synchronizeSequence(const QString &sequence, const QString &table,
                             const QString &column, QStringList &problems);

    DatabaseSession &m_session;
    const bool m_autoMigrate;
    QString m_lastError;
    QStringList m_warnings;
};
