#pragma once

#include <QString>
#include <QStringList>

class QProcess;

// Единая точка запуска внешних команд приложения.
//
// Требование: ВСЕ команды, которые приложение вызывает во внешние процессы
// (systemctl, docker, podman, bash, ...), запускаются от sudo. Чтобы не
// дублировать обёртку в каждом месте, все QProcess::start идут через
// CommandRunner.
//
// Поскольку QProcess создаётся и используется в фоновых потоках без TTY,
// до ввода пароля добавляется флаг `sudo -n` (non-interactive): sudo не
// будет запрашивать пароль и вернёт ошибку. После ввода пароля один раз за
// сессию SudoSession передаёт его CommandRunner, и обёртка переключается на
// `sudo -k -S -p ""` (пароль идёт через stdin, не через аргументы).
// Passwordless sudo (NOPASSWD) при этом не требуется.
//
// Настройки (переменные окружения, приоритет над значениями по умолчанию):
//   DEVOPS_USE_SUDO         включить обёртку sudo (по умолчанию true)
//   DEVOPS_SUDO_EXECUTABLE  путь/имя sudo (по умолчанию "sudo")
//   DEVOPS_SUDO_FLAGS       доп. флаги sudo через пробел (по умолчанию "-n")
//
// Если в SudoSession есть пароль на текущую сессию, вместо `-n` используется
// `-k -S -p ""`, а сам пароль передаётся процессу через stdin. В командной
// строке пароля нет.
namespace CommandRunner {

// Включена ли обёртка sudo.
bool useSudo();

// Путь/имя исполняемого sudo.
QString sudoExecutable();

// Дополнительные флаги sudo (например, -n). Пусто — без флагов.
QStringList sudoFlags();

// Есть ли пароль текущей сессии.
bool hasPassword();

// Сохранить/забыть пароль текущей сессии. Потокобезопасно: CommandRunner
// вызывается из интерфейсного и фоновых потоков.
void setPassword(const QString &password);
void clearPassword();

// Готовы ли команды к запуску: либо sudo выключен, либо пароль уже введён.
bool credentialsReady();

// Обернуть команду. На выходе program/arguments заменяются на:
//   sudo <flags> <program> <args...>
// Если обёртка выключена или программа уже sudo — не меняется.
// passwordMode выставляется в true, если sudo будет читать пароль из stdin.
bool applySudo(QString &program, QStringList &arguments,
               bool *passwordMode = nullptr);

// Запустить процесс: process.start(...) с обёрткой sudo. Если используется
// режим пароля, пароль записывается в stdin процесса.
void start(QProcess &process, const QString &program, const QStringList &arguments);

// Проверка пароля sudo: `sudo -k -S -p "" -v`. Пароль передаётся через stdin.
void startSudoValidation(QProcess &process, const QString &password);

} // namespace CommandRunner
