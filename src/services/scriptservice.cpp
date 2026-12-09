#include "scriptservice.h"

#include <QCoreApplication>
#include <QDir>
#include <QMetaObject>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QVariantMap>

#include <algorithm>

#include "data/databasemigrator.h"
#include "services/commandrunner.h"
#include "services/scriptworker.h"

namespace {

constexpr int defaultRetryIntervalMs = 30000;
constexpr int defaultScriptTimeoutSeconds = 300;

QString expandHome(const QString &value)
{
    if (value == QLatin1String("~"))
        return QDir::homePath();
    if (value.startsWith(QLatin1String("~/")))
        return QDir::homePath() + value.mid(1);
    return value;
}

} // namespace

ScriptService::ScriptService(QObject *parent)
    : QObject(parent)
    , m_config(loadAppConfig())
    , m_db(this)
{
    // Все файлы скриптов живут в каталоге проекта (scripts/). Относительный
    // путь из DEVOPS_SCRIPT_DIR считается от каталога проекта.
    const QString configured = expandHome(m_config.scriptDir);
    if (QDir(configured).isAbsolute()) {
        m_scriptDir = QDir::cleanPath(configured);
    } else {
        const QString projectDir = QString::fromUtf8(DEVOPS_PROJECT_DIR);
        const QString root = projectDir.isEmpty()
            ? QCoreApplication::applicationDirPath()
            : projectDir;
        m_scriptDir = QDir::cleanPath(root + QLatin1Char('/') + configured);
    }

    // QProcess создаётся только в отдельном потоке.
    const int timeoutSeconds = m_config.scriptTimeoutSeconds > 0
                                   ? m_config.scriptTimeoutSeconds
                                   : defaultScriptTimeoutSeconds;
    m_worker = new ScriptWorker(timeoutSeconds * 1000);
    m_worker->moveToThread(&m_workerThread);

    connect(this, &ScriptService::runScriptRequested,
            m_worker, &ScriptWorker::runScript);
    connect(m_worker, &ScriptWorker::finished,
            this, &ScriptService::onScriptRunFinished);
    connect(m_worker, &ScriptWorker::outputReceived,
            this, &ScriptService::onScriptOutputReceived);

    m_workerThread.start();

    refresh();
}

ScriptService::~ScriptService()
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

QVariantList ScriptService::groups() const
{
    return m_groups;
}

QVariantList ScriptService::scripts() const
{
    return m_scripts;
}

int ScriptService::selectedGroupId() const
{
    return m_selectedGroupId;
}

void ScriptService::setSelectedGroupId(int groupId)
{
    if (m_selectedGroupId == groupId)
        return;

    m_selectedGroupId = groupId;
    emit selectedGroupIdChanged();
    rebuildScripts();
}

QString ScriptService::selectedGroupName() const
{
    for (const ScriptGroup &group : m_groupList) {
        if (group.id == m_selectedGroupId)
            return group.name;
    }
    return QString();
}

QString ScriptService::selectedGroupWorkDirectory() const
{
    for (const ScriptGroup &group : m_groupList) {
        if (group.id == m_selectedGroupId)
            return group.workDirectory;
    }
    return QString();
}

bool ScriptService::busy() const
{
    return m_busy;
}

bool ScriptService::databaseAvailable() const
{
    return m_db.isOpen();
}

QString ScriptService::databaseError() const
{
    return m_db.lastError();
}

QString ScriptService::databaseName() const
{
    return m_db.databaseName();
}

QString ScriptService::lastError() const
{
    return m_lastError;
}

QString ScriptService::scriptOutput() const
{
    return m_scriptOutput;
}

QString ScriptService::scriptDirectory() const
{
    return m_scriptDir;
}

void ScriptService::refresh()
{
    if (!ensureConnected()) {
        // Единственный источник данных — PostgreSQL: при потере соединения
        // не показываем устаревший снимок из памяти.
        if (!m_groupList.isEmpty() || !m_scriptList.isEmpty()) {
            clearLists();
            if (m_selectedGroupId != 0) {
                m_selectedGroupId = 0;
                emit selectedGroupIdChanged();
            }
        }
        updateDatabaseState();
        return;
    }

    m_groupList = m_db.loadScriptGroups();
    m_scriptList = m_db.loadScripts(0);

    // Выбранная группа могла быть удалена другим клиентом.
    if (m_selectedGroupId != 0) {
        bool found = false;
        for (const ScriptGroup &group : m_groupList) {
            if (group.id == m_selectedGroupId) {
                found = true;
                break;
            }
        }
        if (!found) {
            m_selectedGroupId = 0;
            emit selectedGroupIdChanged();
        }
    }

    rebuildGroups();
    rebuildScripts();
    setLastError(QString());
    updateDatabaseState();
}

bool ScriptService::createGroup(const QString &name, const QString &workDirectory,
                                const QString &description)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) {
        setLastError(tr("Укажите название группы."));
        return false;
    }

    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }

    const int groupId = m_db.createGroup(trimmedName, expandHome(workDirectory.trimmed()),
                                         description.trimmed());
    if (groupId <= 0) {
        setLastError(m_db.lastError());
        m_db.close();
        updateDatabaseState();
        return false;
    }

    refresh();
    setSelectedGroupId(groupId);
    return true;
}

bool ScriptService::createScript(int groupId, const QString &name,
                                 const QString &body, const QString &description)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) {
        setLastError(tr("Укажите название скрипта."));
        return false;
    }

    if (!QDir().mkpath(m_scriptDir)) {
        setLastError(tr("Не удалось создать каталог скриптов: %1").arg(m_scriptDir));
        return false;
    }

    // Имя файла — безопасная версия названия; при совпадении добавляем счётчик.
    QString baseName = trimmedName;
    baseName.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")),
                     QStringLiteral("_"));
    if (baseName == QLatin1String(".") || baseName == QLatin1String(".."))
        baseName = QStringLiteral("script");
    if (baseName.endsWith(QLatin1String(".sh"), Qt::CaseInsensitive))
        baseName.chop(3);
    if (baseName.isEmpty())
        baseName = QStringLiteral("script");

    QString filePath = m_scriptDir + QLatin1Char('/') + baseName
        + QLatin1String(".sh");
    int suffix = 1;
    while (QFileInfo::exists(filePath)) {
        filePath = m_scriptDir + QLatin1Char('/') + baseName + QLatin1Char('_')
            + QString::number(suffix++) + QLatin1String(".sh");
    }

    // Тело запроса становится файлом: в БД уйдёт только путь к нему.
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setLastError(tr("Не удалось записать файл скрипта: %1")
                         .arg(file.errorString()));
        return false;
    }

    const QByteArray encoded = body.toUtf8();
    const qint64 written = file.write(encoded);
    file.close();
    if (written != encoded.size()) {
        setLastError(tr("Не удалось записать файл скрипта: %1")
                         .arg(file.errorString()));
        QFile::remove(filePath);
        return false;
    }

    QFile::setPermissions(filePath,
                          QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                              | QFile::ReadGroup | QFile::ExeGroup
                              | QFile::ReadOther | QFile::ExeOther);

    if (!ensureConnected()) {
        QFile::remove(filePath);
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }

    const int scriptId = m_db.createScript(groupId, trimmedName, filePath,
                                           description.trimmed());
    if (scriptId <= 0) {
        // Откат: строки в БД нет, файл скрипта не должен остаться брошенным.
        QFile::remove(filePath);
        setLastError(m_db.lastError());
        m_db.close();
        updateDatabaseState();
        return false;
    }

    refresh();
    return true;
}

void ScriptService::runScript(int scriptId)
{
    if (!CommandRunner::credentialsReady()) {
        setLastError(tr("Требуется пароль sudo."));
        return;
    }

    const auto it = std::find_if(m_scriptList.cbegin(), m_scriptList.cend(),
                                 [scriptId](const ScriptInfo &script) {
                                     return script.id == scriptId;
                                 });
    if (it == m_scriptList.cend()) {
        setLastError(tr("Скрипт не найден. Обновите список."));
        return;
    }

    m_scriptOutput.clear();
    emit scriptOutputChanged();

    setBusy(true);
    emit runScriptRequested(it->filePath, workingDirectoryFor(*it));
}

void ScriptService::stopScript()
{
    if (!m_worker)
        return;
    QMetaObject::invokeMethod(m_worker, "stopScript", Qt::QueuedConnection);
}

QVariantMap ScriptService::scriptInfo(int scriptId) const
{
    QVariantMap map;
    for (const ScriptInfo &script : m_scriptList) {
        if (script.id != scriptId)
            continue;
        map.insert(QStringLiteral("id"), script.id);
        map.insert(QStringLiteral("groupId"), script.groupId);
        map.insert(QStringLiteral("name"), script.name);
        map.insert(QStringLiteral("filePath"), script.filePath);
        map.insert(QStringLiteral("description"), script.description);
        map.insert(QStringLiteral("workingDirectory"), workingDirectoryFor(script));
        break;
    }
    return map;
}

QString ScriptService::scriptBody(int scriptId) const
{
    QString filePath;
    for (const ScriptInfo &script : m_scriptList) {
        if (script.id == scriptId) {
            filePath = script.filePath;
            break;
        }
    }
    if (filePath.isEmpty())
        return QString();

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll());
}

QString ScriptService::scriptFilePath(int scriptId) const
{
    for (const ScriptInfo &script : m_scriptList) {
        if (script.id == scriptId)
            return script.filePath;
    }
    return QString();
}

QString ScriptService::scriptName(int scriptId) const
{
    for (const ScriptInfo &script : m_scriptList) {
        if (script.id == scriptId)
            return script.name;
    }
    return QString();
}

QString ScriptService::scriptWorkingDirectory(int scriptId) const
{
    for (const ScriptInfo &script : m_scriptList) {
        if (script.id == scriptId)
            return workingDirectoryFor(script);
    }
    return m_scriptDir;
}

bool ScriptService::saveScriptBody(int scriptId, const QString &body)
{
    QString filePath;
    for (const ScriptInfo &script : m_scriptList) {
        if (script.id == scriptId) {
            filePath = script.filePath;
            break;
        }
    }
    if (filePath.isEmpty()) {
        setLastError(tr("Скрипт не найден. Обновите список."));
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setLastError(tr("Не удалось записать файл скрипта: %1")
                         .arg(file.errorString()));
        return false;
    }
    const QByteArray encoded = body.toUtf8();
    const qint64 written = file.write(encoded);
    file.close();
    if (written != encoded.size()) {
        setLastError(tr("Не удалось записать файл скрипта: %1")
                         .arg(file.errorString()));
        return false;
    }

    setLastError(QString());
    return true;
}

void ScriptService::clearScriptOutput()
{
    if (m_scriptOutput.isEmpty())
        return;
    m_scriptOutput.clear();
    emit scriptOutputChanged();
}

bool ScriptService::removeScript(int scriptId)
{
    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }

    if (!m_db.removeScript(scriptId)) {
        setLastError(m_db.lastError());
        m_db.close();
        updateDatabaseState();
        return false;
    }

    refresh();
    return true;
}

bool ScriptService::removeGroup(int groupId)
{
    if (!ensureConnected()) {
        setLastError(tr("Нет подключения к PostgreSQL: %1").arg(m_db.lastError()));
        updateDatabaseState();
        return false;
    }

    if (!m_db.removeGroup(groupId)) {
        setLastError(m_db.lastError());
        m_db.close();
        updateDatabaseState();
        return false;
    }

    if (m_selectedGroupId == groupId)
        setSelectedGroupId(0);

    refresh();
    return true;
}

void ScriptService::onScriptRunFinished(const QString &filePath, int exitCode,
                                        const QString &output, const QString &error)
{
    setBusy(false);

    QString name = filePath;
    for (const ScriptInfo &script : m_scriptList) {
        if (script.filePath == filePath) {
            name = script.name;
            break;
        }
    }

    // Лог уже наполняется в реальном времени через onScriptOutputReceived.
    // Здесь добираем только дополнительную ошибку (таймаут/остановка/запуск).
    QString report = m_scriptOutput;

    // Если реального потока не было (например, нет пароля sudo), добавить output.
    if (!output.isEmpty() && !report.contains(output)) {
        if (!report.isEmpty())
            report += QLatin1Char('\n');
        report += output;
    }

    if (!error.isEmpty() && !report.contains(error)) {
        if (!report.isEmpty())
            report += QLatin1Char('\n');
        report += error;
    }

    if (report != m_scriptOutput) {
        m_scriptOutput = report;
        emit scriptOutputChanged();
    }

    emit scriptFinished(name, exitCode, m_scriptOutput, exitCode == 0);
}

void ScriptService::onScriptOutputReceived(const QString &filePath,
                                           const QString &stream,
                                           const QString &chunk)
{
    Q_UNUSED(filePath)
    if (chunk.isEmpty())
        return;

    // stdout/stderr объединяем в один лог; порядок сохраняется по поступлению.
    m_scriptOutput += chunk;
    emit scriptOutputChanged();
    emit scriptLogReceived(stream, chunk);
}

bool ScriptService::ensureConnected()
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

    // Скриптовые таблицы готовит тот же мигратор (autoMigrate = true).
    if (!m_db.prepareSchema(true)) {
        setLastError(tr("Не удалось подготовить схему БД: %1").arg(m_db.lastError()));
        m_db.close();
        updateDatabaseState();
        return false;
    }

    return true;
}

void ScriptService::closeConnection()
{
    m_db.close();
}

void ScriptService::updateDatabaseState()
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

void ScriptService::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;

    m_lastError = error;
    emit lastErrorChanged();
}

void ScriptService::setBusy(bool busy)
{
    if (m_busy == busy)
        return;

    m_busy = busy;
    emit busyChanged();
}

void ScriptService::clearLists()
{
    m_groupList.clear();
    m_scriptList.clear();
    rebuildGroups();
    rebuildScripts();
}

void ScriptService::rebuildGroups()
{
    QHash<int, int> scriptCounts;
    for (const ScriptInfo &script : m_scriptList)
        ++scriptCounts[script.groupId];

    QVariantList list;
    list.reserve(m_groupList.size());

    for (const ScriptGroup &group : m_groupList) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), group.id);
        map.insert(QStringLiteral("name"), group.name);
        map.insert(QStringLiteral("workDirectory"), group.workDirectory);
        map.insert(QStringLiteral("description"), group.description);
        map.insert(QStringLiteral("scriptCount"), scriptCounts.value(group.id));
        list.append(map);
    }

    m_groups = list;
    emit groupsChanged();
}

void ScriptService::rebuildScripts()
{
    QVariantList list;

    for (const ScriptInfo &script : m_scriptList) {
        if (m_selectedGroupId > 0 && script.groupId != m_selectedGroupId)
            continue;

        QVariantMap map;
        map.insert(QStringLiteral("id"), script.id);
        map.insert(QStringLiteral("groupId"), script.groupId);
        map.insert(QStringLiteral("name"), script.name);
        map.insert(QStringLiteral("filePath"), script.filePath);
        map.insert(QStringLiteral("description"), script.description);
        list.append(map);
    }

    m_scripts = list;
    emit scriptsChanged();
}

QString ScriptService::workingDirectoryFor(const ScriptInfo &script) const
{
    for (const ScriptGroup &group : m_groupList) {
        if (group.id != script.groupId)
            continue;

        const QString workDirectory = expandHome(group.workDirectory.trimmed());
        if (!workDirectory.isEmpty())
            return workDirectory;
        break;
    }

    // Без каталога группы скрипт запускается рядом со своими файлами.
    return m_scriptDir;
}
