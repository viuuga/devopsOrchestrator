#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <memory>

#include "config/appconfig.h"
#include "data/dbworker.h"
#include "data/scriptgroup.h"
#include "data/scriptinfo.h"
#include "services/scripts/scriptfilestore.h"

class ScriptWorker;

// Фасад управления bash-скриптами для QML.
//
// Все запросы к базе данных проходят через dbWorker (весь SQL — в
// dbworker.cpp). Тело скрипта хранится файлом в каталоге проекта (scripts/),
// в БД записывается только путь к файлу. QProcess создаётся только в
// отдельном потоке (ScriptWorker); создание файлов и работа с БД — в
// интерфейсном потоке.
class ScriptService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)
    Q_PROPERTY(QVariantList scripts READ scripts NOTIFY scriptsChanged)
    Q_PROPERTY(int selectedGroupId READ selectedGroupId WRITE setSelectedGroupId
                   NOTIFY selectedGroupIdChanged)
    Q_PROPERTY(QString selectedGroupName READ selectedGroupName
                   NOTIFY selectedGroupIdChanged)
    Q_PROPERTY(QString selectedGroupWorkDirectory READ selectedGroupWorkDirectory
                   NOTIFY selectedGroupIdChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool databaseAvailable READ databaseAvailable NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseError READ databaseError NOTIFY databaseChanged)
    Q_PROPERTY(QString databaseName READ databaseName NOTIFY databaseChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString scriptOutput READ scriptOutput NOTIFY scriptOutputChanged)
    Q_PROPERTY(QString scriptDirectory READ scriptDirectory CONSTANT)

public:
    explicit ScriptService(QObject *parent = nullptr);
    ~ScriptService() override;

    QVariantList groups() const;
    QVariantList scripts() const;

    int selectedGroupId() const;
    void setSelectedGroupId(int groupId);
    QString selectedGroupName() const;
    QString selectedGroupWorkDirectory() const;

    bool busy() const;
    bool databaseAvailable() const;
    QString databaseError() const;
    QString databaseName() const;
    QString lastError() const;
    QString scriptOutput() const;
    QString scriptDirectory() const;

    // Перечитать группы и скрипты из БД.
    Q_INVOKABLE void refresh();

    // Создать группу (название + рабочий каталог запуска) и сразу выбрать её.
    Q_INVOKABLE bool createGroup(const QString &name, const QString &workDirectory,
                                 const QString &description);

    // Записать тело в файл скрипта, а в БД — только путь к нему.
    Q_INVOKABLE bool createScript(int groupId, const QString &name,
                                  const QString &body, const QString &description);

    // Запустить скрипт в отдельном потоке (bash из рабочего каталога группы).
    Q_INVOKABLE void runScript(int scriptId, const QString &arguments = QString());

    // Переключить активный скрипт для отображения его лога.
    Q_INVOKABLE void setActiveScript(int scriptId);

    // Остановить текущий запуск скрипта.
    Q_INVOKABLE void stopScript();

    Q_INVOKABLE bool removeScript(int scriptId);
    Q_INVOKABLE bool removeGroup(int groupId);

    // Страница скрипта: метаданные, тело файла, рабочий каталог.
    Q_INVOKABLE QVariantMap scriptInfo(int scriptId) const;
    Q_INVOKABLE QString scriptBody(int scriptId) const;
    Q_INVOKABLE QString scriptFilePath(int scriptId) const;
    Q_INVOKABLE QString scriptName(int scriptId) const;
    Q_INVOKABLE QString scriptWorkingDirectory(int scriptId) const;

    // Сохранить тело скрипта в файл (путь в БД не меняется).
    Q_INVOKABLE bool saveScriptBody(int scriptId, const QString &body);

    // Очистить лог текущего/последнего запуска.
    Q_INVOKABLE void clearScriptOutput();

    // История логов запуска скрипта (из таблицы logs) и чтение файла лога.
    Q_INVOKABLE QVariantList scriptLogs(int scriptId);
    Q_INVOKABLE QString readLogFile(const QString &logPath) const;

signals:
    void groupsChanged();
    void scriptsChanged();
    void selectedGroupIdChanged();
    void busyChanged();
    void databaseChanged();
    void lastErrorChanged();
    void scriptOutputChanged();

    // Порция лога в реальном времени. stream: "stdout" / "stderr".
    void scriptLogReceived(const QString &stream, const QString &chunk);

    // Итог запуска: имя скрипта, код возврата, объединённый вывод, успех.
    void scriptFinished(const QString &name, int exitCode,
                        const QString &output, bool success);
    void scriptLogsChanged(int scriptId);

    // В фоновый поток.
    void runScriptRequested(const QString &filePath,
                            const QString &workingDirectory,
                            const QStringList &arguments);

private slots:
    void onScriptRunFinished(const QString &filePath, int exitCode,
                             const QString &output, const QString &error);
    void onScriptOutputReceived(const QString &filePath, const QString &stream,
                                const QString &chunk);

private:
    bool ensureConnected();
    void closeConnection();
    void updateDatabaseState();
    void setLastError(const QString &error);
    void setBusy(bool busy);
    void clearLists();
    void rebuildGroups();
    void rebuildScripts();
    QString workingDirectoryFor(const ScriptInfo &script) const;

    AppConfig m_config;
    QString m_scriptDir;

    dbWorker m_db;
    ScriptFileStore m_fileStore;
    QElapsedTimer m_retryTimer;

    QThread m_workerThread;
    ScriptWorker *m_worker = nullptr;

    QVector<ScriptGroup> m_groupList;
    QVector<ScriptInfo> m_scriptList;
    QVariantList m_groups;
    QVariantList m_scripts;

    int m_selectedGroupId = 0;
    bool m_busy = false;
    bool m_databaseKnown = false;
    bool m_lastDatabaseAvailable = false;
    QString m_lastDatabaseError;
    QString m_lastError;
    QString m_scriptOutput;
    QString m_activeScriptFilePath;
    QHash<QString, QString> m_scriptOutputs;
};
