#pragma once

#include <QString>

// Работа с файлами bash-скриптов.
//
// Выделено из ScriptService: создание уникального файла, безопасное имя,
// запись/чтение тела, права на исполнение. Класс не знает о БД и QProcess;
// ScriptService остаётся фасадом для QML и координирует записи в PostgreSQL.
class ScriptFileStore {
public:
    // Создать каталог при необходимости, выбрать свободное имя, записать тело,
    // сделать файл исполняемым. Возвращает полный путь или пустую строку;
    // причина ошибки (если есть) кладётся в `error`.
    QString createExecutableScript(const QString &directory, const QString &name,
                                   const QString &body, QString *error) const;

    // Полностью перезаписать существующий файл телом. `error` может быть nullptr.
    bool write(const QString &filePath, const QString &body, QString *error) const;

    // Прочитать тело файла. Пустая строка при невозможности прочитать.
    QString read(const QString &filePath) const;

    // Безопасное базовое имя файла из произвольного названия скрипта.
    static QString sanitizeBaseName(QString name);
};
