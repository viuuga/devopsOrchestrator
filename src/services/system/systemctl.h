#pragma once

#include <QString>
#include <QStringList>

// Единая точка знания о командной строке systemctl.
//
// Раньше путь к systemctl и набор аргументов дублировались в трёх классах.
// Теперь ServicePoller, ServiceAction и ServiceSystemWorker используют один
// и тот же набор констант.
namespace Systemctl {

QString executable();
bool isAvailable();

QStringList listUnitFilesArguments();
QStringList listUnitsArguments();
QStringList actionArguments(const QString &action, const QString &unitName);

} // namespace Systemctl
