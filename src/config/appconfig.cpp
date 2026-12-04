#include "appconfig.h"

#include <QString>

namespace {

bool environmentFlag(const char *name, bool fallback)
{
    const QString value = QString::fromLocal8Bit(qgetenv(name)).trimmed().toLower();
    if (value.isEmpty())
        return fallback;
    return value != QLatin1String("0")
           && value != QLatin1String("false")
           && value != QLatin1String("no")
           && value != QLatin1String("off");
}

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

} // namespace

AppConfig loadAppConfig()
{
    AppConfig config;

    config.database.host = environmentString("DEVOPS_DB_HOST", config.database.host);
    config.database.port = environmentInt("DEVOPS_DB_PORT", config.database.port);
    config.database.name = environmentString("DEVOPS_DB_NAME", config.database.name);
    config.database.user = environmentString("DEVOPS_DB_USER", config.database.user);
    config.database.password = environmentString("DEVOPS_DB_PASSWORD", QString());
    config.database.connectTimeoutMs =
        environmentInt("DEVOPS_DB_CONNECT_TIMEOUT", config.database.connectTimeoutMs);
    config.database.autoMigrate = environmentFlag("DEVOPS_DB_AUTO_MIGRATE", true);
    config.database.retryIntervalMs =
        environmentInt("DEVOPS_DB_RETRY_INTERVAL_SECONDS", 30) * 1000;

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
