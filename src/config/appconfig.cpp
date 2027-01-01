#include "appconfig.h"

#include <QDir>
#include <QStandardPaths>
#include <QString>
#include <limits>

namespace {

int environmentInt(const char *name, int fallback)
{
    bool ok = false;
    const int value = qEnvironmentVariableIntValue(name, &ok);
    return ok && value > 0 ? value : fallback;
}

QString environmentString(const char *name, const QString &fallback)
{
    const QString value = QString::fromLocal8Bit(qgetenv(name));
    return value.isEmpty() ? fallback : value;
}

QString defaultDatabasePath()
{
    QString baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (baseDir.isEmpty())
        baseDir = QDir::currentPath();
    return QDir(baseDir).filePath(QStringLiteral("devops_orchestrator.db"));
}

} // namespace

AppConfig loadAppConfig()
{
    AppConfig config;

    config.database.path = environmentString("DEVOPS_DB_PATH", defaultDatabasePath());
    config.database.busyTimeoutMs =
        environmentInt("DEVOPS_DB_BUSY_TIMEOUT_MS", config.database.busyTimeoutMs);
    const int retrySeconds = qMin(
        environmentInt("DEVOPS_DB_RETRY_INTERVAL_SECONDS", 30),
        std::numeric_limits<int>::max() / 1000);
    config.database.retryIntervalMs = retrySeconds * 1000;

    config.systemPollIntervalMs =
        environmentInt("DEVOPS_SYSTEM_POLL_INTERVAL_MS", config.systemPollIntervalMs);
    config.uiDbRefreshIntervalMs =
        environmentInt("DEVOPS_UI_DB_REFRESH_INTERVAL_MS", config.uiDbRefreshIntervalMs);
    config.historyLimit = environmentInt("DEVOPS_HISTORY_LIMIT", config.historyLimit);

    config.scriptDir = environmentString("DEVOPS_SCRIPT_DIR", config.scriptDir);
    config.scriptTimeoutSeconds =
        environmentInt("DEVOPS_SCRIPT_TIMEOUT_SECONDS", config.scriptTimeoutSeconds);

    return config;
}
