#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

// Общие помощники запуска синхронных команд docker/podman.
//
// Сами команды запускаются только из фонового потока через CommandRunner;
// этот класс-namespace лишь не дублирует логику ожидания/чтения вывода,
// которая раньше копировалась между ContainerWorker и его подзадачами.
namespace ContainerProcess {

// Запустить команду (через CommandRunner::start) и дождаться завершения.
// Возвращает true при нормальном выходе с кодом 0. stdout/stderr
// (если указатели не nullptr) заполняются прочитанными байтами.
bool runSync(const QString &program, const QStringList &arguments, int timeoutMs,
             QByteArray *stdOut = nullptr, QByteArray *stdErr = nullptr);

// Короткая проверка «команда успешно отработала».
bool commandSucceeds(const QString &program, const QStringList &arguments,
                     int timeoutMs);

// Декодировать вывод процесса и обрезать пробелы по краям.
QString decoded(const QByteArray &data);

// Поддерживаемые движки контейнеров.
bool isSupportedEngine(const QString &engine);

} // namespace ContainerProcess
