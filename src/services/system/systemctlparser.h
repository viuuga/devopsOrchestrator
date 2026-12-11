#pragma once

#include <QByteArray>
#include <QMap>
#include <QString>

#include "services/system/servicestate.h"

// Разбор текстового вывода systemctl.
//
// Класс не запускает процессы и не знает о БД: на вход приходит stdout,
// на выходе — заполненный набор ServiceState. Это позволяет тестировать
// разбор отдельно от QProcess.
class SystemctlParser {
public:
    static void parseUnitFiles(const QByteArray &output,
                               QMap<QString, ServiceState> &entries);
    static void parseUnits(const QByteArray &output,
                           QMap<QString, ServiceState> &entries);
};
