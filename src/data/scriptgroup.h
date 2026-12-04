#pragma once

#include <QString>

// Группа bash-скриптов: название и рабочий каталог, из которого запускаются
// входящие в неё скрипты.
//
// Это value object: он не знает ни о базе данных, ни о процессах и не хранит
// никаких ресурсов. Описание группы в БД — таблица SCRIPT_GROUP.
struct ScriptGroup
{
    int id = 0;
    QString name;
    QString workDirectory;
    QString description;

    bool operator==(const ScriptGroup &other) const
    {
        return id == other.id
            && name == other.name
            && workDirectory == other.workDirectory
            && description == other.description;
    }

    bool operator!=(const ScriptGroup &other) const
    {
        return !(*this == other);
    }
};
