#pragma once

#include <QString>

// Bash-скрипт в том виде, в котором он хранится в таблице BASH_SCRIPT.
//
// В БД лежит только путь к файлу (filePath), название и группа: тело скрипта
// остаётся файлом в каталоге проекта и в базу не записывается.
struct ScriptInfo
{
    int id = 0;
    int groupId = 0;
    QString name;
    QString filePath;
    QString description;

    bool operator==(const ScriptInfo &other) const
    {
        return id == other.id
            && groupId == other.groupId
            && name == other.name
            && filePath == other.filePath
            && description == other.description;
    }

    bool operator!=(const ScriptInfo &other) const
    {
        return !(*this == other);
    }
};
