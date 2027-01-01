# DevOps Orchestrator

**[Download Latest Release / Скачать последний релиз](https://github.com/viuuga/devopsOrchestrator/releases/latest)**

---

## English

**DevOps Orchestrator** is a lightweight desktop application built with **Qt 6 / QML (C++)** for managing Linux `systemd` services, Bash scripts, and Docker/Podman containers from a single interface.

It uses an embedded **SQLite** database (`QSQLITE`) that starts automatically with the app — no external database server or manual schema setup required.

### Features

- **Linux Services (`systemd`)**
  - View, search, and filter all services (`all`, `active`, `inactive`, `failed`) with status change history.
  - Group services into custom groups (**Groups** tab opens by default, with a quick toggle to **All services**).
  - Run batch actions on an entire group (`start`, `stop`, `restart`, `reload`, `enable`, `disable`) or manage individual services.
- **Bash Scripts**
  - Organize scripts into groups with working directories.
  - Create, edit, run, and delete scripts with real-time output and saved log history.
- **Containers (Docker / Podman)**
  - View running and stopped containers, pull images, create containers, and run `start` / `stop` / `restart` / `rm`.
  - Attach scripts to containers — the script is automatically copied into the target container directory (`mkdir -p`, `cp`, `chmod +x`).
  - Interactive **File tree** explorer inside running containers: browse directories, create/delete/edit files and folders, and launch `.sh` scripts directly.
  - Shared live streaming log viewer (`stdout` / `stderr`) for scripts running inside containers.
- **Security & Configuration**
  - Single-session `sudo` prompt with an optional **Remember password** checkbox (stored strictly outside the repository in `~/.config/DevOpsOrchestrator/sudo_auth.dat` with `0600` permissions, machine-bound obfuscation, and automatic invalidation on failure or clear).
  - Local SQLite database created automatically at `~/.local/share/DevOpsOrchestrator/DevOpsOrchestrator/devops_orchestrator.db` (override via `DEVOPS_DB_PATH`).
  - All settings can be configured via environment variables or a `.env` file (see [`.env.example`](.env.example)).

### Requirements

- Linux with `systemd`
- Qt 6 (6.8+, modules `Quick` and `Sql` with `QSQLITE`)
- CMake 3.16+ and a C++17 compiler (Ninja or Make)
- `sudo` (if running privileged actions)
- Optional: `docker` and/or `podman`

### Build & Run

```bash
cp .env.example .env   # optional
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/appproject_1
```

### Configuration (`.env`)

| Variable | Default | Description |
| --- | --- | --- |
| `DEVOPS_DB_PATH` | `AppDataLocation/devops_orchestrator.db` | Path to local SQLite database file |
| `DEVOPS_DB_BUSY_TIMEOUT_MS` | `5000` | SQLite busy timeout (ms) |
| `DEVOPS_DB_RETRY_INTERVAL_SECONDS` | `30` | Reconnect retry interval (s) |
| `DEVOPS_SYSTEM_POLL_INTERVAL_MS` | `10000` | `systemd` background poll interval (ms) |
| `DEVOPS_UI_DB_REFRESH_INTERVAL_MS` | `2000` | UI database refresh interval (ms) |
| `DEVOPS_HISTORY_LIMIT` | `100` | Service status history entries limit |
| `DEVOPS_SCRIPT_DIR` | `scripts` | Directory for local Bash script files |
| `DEVOPS_SCRIPT_TIMEOUT_SECONDS` | `300` | Script execution timeout (s) |

---

## Русский

**DevOps Orchestrator** — лёгкое десктопное приложение на **Qt 6 / QML (C++)** для управления службами `systemd`, Bash-скриптами и контейнерами Docker/Podman из единого интерфейса.

В качестве хранилища используется встраиваемая база данных **SQLite** (`QSQLITE`), которая создаётся и запускается вместе с приложением — отдельный сервер БД и ручное создание таблиц не требуются.

### Возможности

- **Службы Linux (`systemd`)**
  - Просмотр, поиск и фильтрация всех служб (`все`, `активные`, `остановленные`, `с ошибками`) с историей изменений статусов.
  - Объединение служб в группы (по умолчанию открывается вкладка **«Группы»**, с переключением на **«Все службы»** и обратно).
  - Массовые действия для всей группы (`запустить все`, `остановить все`, `перезапустить все`, `перечитать все`, `в автозапуск`, `из автозапуска`) и управление отдельными службами.
- **Bash-скрипты**
  - Группировка скриптов с указанием рабочей директории.
  - Создание, редактирование, удаление и запуск скриптов с выводом логов в реальном времени и историей запусков.
- **Контейнеры (Docker / Podman)**
  - Просмотр запущенных и остановленных контейнеров, загрузка образов, создание контейнеров и управление (`start` / `stop` / `restart` / `rm`).
  - При привязывании скрипта к контейнеру файл автоматически копируется в указанную директорию внутри контейнера (`mkdir -p`, `cp`, `chmod +x`).
  - Интерактивное **«Файловое дерево»** внутри запущенного контейнера: навигация по каталогам, создание, редактирование и удаление файлов/папок, прямой запуск `.sh`-скриптов.
  - Общий журнал потоковых логов (`stdout` / `stderr`) с автопрокруткой при запуске скриптов в контейнере.
- **Безопасность и конфигурация**
  - Авторизация `sudo` на текущую сессию с чекбоксом **«Запомнить пароль»** (сохраняется строго вне репозитория в `~/.config/DevOpsOrchestrator/sudo_auth.dat` с правами `0600` и привязкой к машине; автоматически удаляется при ошибке входа или сбросе).
  - Локальная база SQLite создаётся автоматически (путь можно переопределить через `DEVOPS_DB_PATH`).
  - Настройка параметров через переменные окружения или файл `.env` (шаблон — в [`.env.example`](.env.example)).

### Требования

- Linux с `systemd`
- Qt 6 (6.8+, модули `Quick` и `Sql` с драйвером `QSQLITE`)
- CMake 3.16+ и компилятор C++17 (Ninja или Make)
- `sudo` (для выполнения привилегированных команд)
- Опционально: `docker` и/или `podman`

### Сборка и запуск

```bash
cp .env.example .env   # необязательно
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/appproject_1
```

### Основные переменные окружения (`.env`)

| Переменная | По умолчанию | Описание |
| --- | --- | --- |
| `DEVOPS_DB_PATH` | `AppDataLocation/devops_orchestrator.db` | Путь к локальному файлу БД SQLite |
| `DEVOPS_DB_BUSY_TIMEOUT_MS` | `5000` | Тайм-аут ожидания блокировки SQLite (мс) |
| `DEVOPS_DB_RETRY_INTERVAL_SECONDS` | `30` | Интервал повторного подключения (с) |
| `DEVOPS_SYSTEM_POLL_INTERVAL_MS` | `10000` | Период фонового опроса `systemd` (мс) |
| `DEVOPS_UI_DB_REFRESH_INTERVAL_MS` | `2000` | Период обновления данных в интерфейсе (мс) |
| `DEVOPS_HISTORY_LIMIT` | `100` | Количество записей истории статусов службы |
| `DEVOPS_SCRIPT_DIR` | `scripts` | Каталог для файлов Bash-скриптов |
| `DEVOPS_SCRIPT_TIMEOUT_SECONDS` | `300` | Тайм-аут выполнения скрипта (с) |
