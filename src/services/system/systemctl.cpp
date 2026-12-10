#include "services/system/systemctl.h"

#include <QStandardPaths>

namespace Systemctl {

namespace {

QString cachedExecutable()
{
    static const QString path =
        QStandardPaths::findExecutable(QStringLiteral("systemctl"));
    return path;
}

} // namespace

QString executable()
{
    return cachedExecutable();
}

bool isAvailable()
{
    return !cachedExecutable().isEmpty();
}

QStringList listUnitFilesArguments()
{
    return {
        QStringLiteral("list-unit-files"),
        QStringLiteral("--type=service"),
        QStringLiteral("--no-legend"),
        QStringLiteral("--no-pager"),
        QStringLiteral("--plain")
    };
}

QStringList listUnitsArguments()
{
    return {
        QStringLiteral("list-units"),
        QStringLiteral("--type=service"),
        QStringLiteral("--all"),
        QStringLiteral("--no-legend"),
        QStringLiteral("--no-pager"),
        QStringLiteral("--plain")
    };
}

QStringList actionArguments(const QString &action, const QString &unitName)
{
    return {action, QStringLiteral("--"), unitName};
}

} // namespace Systemctl
