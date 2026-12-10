#include "services/system/servicefiltermodel.h"

#include <QtGlobal>

#include "services/system/servicemodel.h"

ServiceFilterModel::ServiceFilterModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    setSortCaseSensitivity(Qt::CaseInsensitive);
    sort(0);
}

void ServiceFilterModel::setServiceModel(ServiceModel *model)
{
    setSourceModel(model);
    sort(0);
}

void ServiceFilterModel::invalidateRows()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    beginFilterChange();
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    invalidateFilter();
#endif
}

QString ServiceFilterModel::searchText() const
{
    return m_searchText;
}

void ServiceFilterModel::setSearchText(const QString &text)
{
    if (m_searchText == text)
        return;

    m_searchText = text;
    invalidateRows();
    emit searchTextChanged();
}

QString ServiceFilterModel::stateFilter() const
{
    return m_stateFilter;
}

void ServiceFilterModel::setStateFilter(const QString &filter)
{
    const QString normalized = filter.trimmed().isEmpty()
        ? QStringLiteral("all")
        : filter.trimmed();

    if (m_stateFilter == normalized)
        return;

    m_stateFilter = normalized;
    invalidateRows();
    emit stateFilterChanged();
}

bool ServiceFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (!sourceModel())
        return false;

    const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
    const QString unitName = sourceModel()->data(index, ServiceModel::UnitNameRole).toString();
    const QString description = sourceModel()->data(index, ServiceModel::DescriptionRole).toString();
    const QString activeState = sourceModel()->data(index, ServiceModel::ActiveStateRole).toString();

    const QString search = m_searchText.trimmed();
    if (!search.isEmpty()) {
        if (!unitName.contains(search, Qt::CaseInsensitive)
            && !description.contains(search, Qt::CaseInsensitive)) {
            return false;
        }
    }

    if (m_stateFilter == QLatin1String("active"))
        return activeState == QLatin1String("active");
    if (m_stateFilter == QLatin1String("inactive"))
        return activeState == QLatin1String("inactive");
    if (m_stateFilter == QLatin1String("failed"))
        return activeState == QLatin1String("failed");

    return true;
}

bool ServiceFilterModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const QString leftName = left.data(ServiceModel::UnitNameRole).toString();
    const QString rightName = right.data(ServiceModel::UnitNameRole).toString();
    return leftName.compare(rightName, Qt::CaseInsensitive) < 0;
}
