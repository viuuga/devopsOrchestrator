#pragma once

#include <QString>

// Типизированная конфигурация приложения.
//
// Все параметры загружаются из переменных окружения (они имеют приоритет над
// значениями в файле .env, который загружается EnvLoader до старта приложения).
// Единственное место, где происходит чтение настроек — здесь, поэтому остальной
// код не размазан по вызовам qgetenv / QSettings.
struct DatabaseConfig {
    QString host = QStringLiteral("localhost");
    int port = 5432;
    QString name = QStringLiteral("project_1");
    QString user = QStringLiteral("postgres");
    QString password;
    int connectTimeoutMs = 3000;
    bool autoMigrate = true;
    int retryIntervalMs = 30000; // миллисекунды между попытками переподключения
};

struct AppConfig {
    DatabaseConfig database;
    int systemPollIntervalMs = 10000;  // опрос системы фоновым потоком (мс)
    int uiDbRefreshIntervalMs = 2000;  // перечитывание данных из БД интерфейсом (мс)
    int historyLimit = 100;            // записей истории службы в панели
    QString scriptDir = QStringLiteral("scripts"); // каталог файлов скриптов
    int scriptTimeoutSeconds = 300;    // тайм-аут выполнения bash-скрипта (с)
};

// Загрузить конфигурацию из окружения с умолчаниями выше.
AppConfig loadAppConfig();
