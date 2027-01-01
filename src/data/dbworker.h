#pragma once

#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QVector>
#include <memory>

#include "data/containerinfo.h"
#include "data/scriptgroup.h"
#include "data/scriptinfo.h"
#include "services/system/servicestate.h"

class DatabaseSession;

// Единая точка доступа к локальной БД SQLite.
//
// Все SQL-запросы проекта живут только в dbworker.cpp. Каждый модуль, которому
// нужна база, работает через dbWorker (создаёт свой экземпляр в своём потоке,
// чтобы у QSqlDatabase не было конфликтов affinity потоков).
//
// UI-поток: ServiceDatabaseReader, ScriptService.
// Фоновый поток: SystemStateWriter (свой экземпляр, своя сессия).
//
// Никакого кэша в памяти и никакого fallback: интерфейс показывает только то,
// что есть в базе на момент запроса.
class dbWorker : public QObject
{
    Q_OBJECT

public:
    explicit dbWorker(QObject *parent = nullptr);
    ~dbWorker() override;

    bool open(const QString &databasePath, int busyTimeoutMs = 5000);
    void close();

    bool isOpen() const;
    QString databaseName() const;
    QString lastError() const;
    QString warningString() const;

    // -------- Чтение --------
    QVector<ServiceState> loadServices();
    QVariantList loadHistory(const QString &unitName, int limit);

    // -------- Скрипты --------
    QVector<ScriptGroup> loadScriptGroups();
    QVector<ScriptInfo> loadScripts(int groupId);

    int createGroup(const QString &name, const QString &workDirectory,
                    const QString &description);
    int createScript(int groupId, const QString &name,
                     const QString &filePath, const QString &description);
    bool removeScript(int scriptId);
    bool removeGroup(int groupId);

    // -------- Логи скриптов --------
    bool saveScriptLog(int scriptId, const QString &logPath);
    QVariantList loadScriptLogs(int scriptId, int limit = 100);

    // -------- Контейнеры --------
    QVector<ContainerInfo> loadContainers();

    // Синхронизировать таблицу CONTAINER текущим снимком docker ps -a /
    // podman ps -a: UPSERT по Container_id + удаление исчезнувших контейнеров.
    // Привязки групп (CONTAINER_SCRIPT_GROUP) к оставшимся контейнерам
    // сохраняются.
    bool syncContainers(const QVector<ContainerInfo> &containers);

    // -------- Привязка групп bash-скриптов к контейнерам --------
    // Группы привязываются к Container_id; всё через CONTAINER_SCRIPT_GROUP.
    bool attachScriptGroup(const QString &containerId, int groupId);
    bool detachScriptGroup(const QString &containerId, int groupId);
    QVector<ScriptGroup> loadContainerScriptGroups(const QString &containerId);

    // -------- Привязка ОТДЕЛЬНОГО скрипта к контейнеру --------
    // containerScriptPath — путь внутри контейнера, где скрипт хранится и запускается.
    bool attachScriptToContainer(const QString &containerId, int scriptId,
                                 const QString &containerScriptPath);
    bool detachScriptFromContainer(const QString &containerId, int scriptId);
    bool setContainerScriptPath(const QString &containerId, int scriptId,
                                const QString &containerScriptPath);
    QVariantList loadContainerScripts(const QString &containerId);

    // -------- Запись состояния системы --------
    // Полная синхронизация состояния systemd в БД в одной транзакции.
    bool syncServices(const QVector<ServiceState> &services);

    // -------- Группы служб --------
    QVariantList loadServiceGroups();
    int createServiceGroup(const QString &name, const QString &description);
    bool removeServiceGroup(int groupId);
    bool addServiceToGroup(int groupId, const QString &unitName);
    bool removeServiceFromGroup(int groupId, const QString &unitName);
    QStringList loadServiceGroupMembers(int groupId);
    QVariantList loadGroupsForService(const QString &unitName);

    // -------- Схема --------
    // Проверяет обязательные таблицы в SQLite и при отсутствии создаёт схему.
    bool verifySchema();

signals:
    void dbError(const QString &error);
    void connectionStateChanged(bool available);

private:
    bool ensureOpen();
    void setError(const QString &error);
    void setWarning(const QString &warning);

    // Вспомогательно: текущие статусы служб для обнаружения переходов.
    bool loadPreviousStatuses(QHash<QString, QString> &previous);

    std::unique_ptr<DatabaseSession> m_session;

    QString m_error;
    QString m_warning;
};
