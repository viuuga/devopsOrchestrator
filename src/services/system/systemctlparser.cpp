#include "services/system/systemctlparser.h"

#include <QRegularExpression>
#include <QStringList>

namespace {

// systemctl может предварять строку маркером состояния (●, ○, *) или
// другим символом. Поэтому не привязываемся к конкретному маркеру, а ищем
// первый токен, похожий на имя service-юнита.
int unitTokenIndex(const QStringList &tokens, int maximumIndex)
{
    const int last = qMin(maximumIndex, tokens.size() - 1);
    for (int i = 0; i <= last; ++i) {
        if (tokens.at(i).endsWith(QLatin1String(".service")))
            return i;
    }
    return -1;
}

QStringList splitColumns(const QString &line)
{
    static const QRegularExpression whitespace(QStringLiteral("\\s+"));
    return line.split(whitespace, Qt::SkipEmptyParts);
}

} // namespace

void SystemctlParser::parseUnitFiles(const QByteArray &output,
                                     QMap<QString, ServiceState> &entries)
{
    const QString text = QString::fromLocal8Bit(output);
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);

    for (const QString &rawLine : lines) {
        const QStringList tokens = splitColumns(rawLine.trimmed());
        const int unitIndex = unitTokenIndex(tokens, 1);
        if (unitIndex < 0 || tokens.size() <= unitIndex + 1)
            continue;

        const QString unitName = tokens.at(unitIndex);
        const QString fileState = tokens.at(unitIndex + 1);

        ServiceState entry = entries.value(unitName);
        entry.unitName = unitName;
        entry.unitFileState = fileState;
        entry.loadState = QStringLiteral("not-loaded");
        entry.activeState = QStringLiteral("inactive");
        entry.subState = QStringLiteral("dead");
        entry.refreshCapabilities();

        entries.insert(unitName, entry);
    }
}

void SystemctlParser::parseUnits(const QByteArray &output,
                                 QMap<QString, ServiceState> &entries)
{
    const QString text = QString::fromLocal8Bit(output);
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);

    for (const QString &rawLine : lines) {
        const QStringList tokens = splitColumns(rawLine.trimmed());
        const int unitIndex = unitTokenIndex(tokens, 1);
        if (unitIndex < 0 || tokens.size() <= unitIndex + 3)
            continue;

        const QString unitName = tokens.at(unitIndex);

        ServiceState entry = entries.value(unitName);
        entry.unitName = unitName;
        entry.loadState = tokens.at(unitIndex + 1);
        entry.activeState = tokens.at(unitIndex + 2);
        entry.subState = tokens.at(unitIndex + 3);
        entry.description = tokens.mid(unitIndex + 4).join(QLatin1Char(' '));
        entry.refreshCapabilities();

        entries.insert(unitName, entry);
    }
}
