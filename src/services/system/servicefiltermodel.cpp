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
    m_trimmedSearch = text.trimmed();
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

    if (!m_trimmedSearch.isEmpty()) {
        const QString unitName = sourceModel()->data(index, ServiceModel::UnitNameRole).toString();
        const QString description = sourceModel()->data(index, ServiceModel::DescriptionRole).toString();
        if (!unitName.contains(m_trimmedSearch, Qt::CaseInsensitive)
            && !description.contains(m_trimmedSearch, Qt::CaseInsensitive)) {
            return false;
        }
    }

    if (m_stateFilter == QLatin1String("all"))
        return true;

    const QString activeState = sourceModel()->data(index, ServiceModel::ActiveStateRole).toString();
    return activeState == m_stateFilter;
}

bool ServiceFilterModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const QString leftName = left.data(ServiceModel::UnitNameRole).toString();
    const QString rightName = right.data(ServiceModel::UnitNameRole).toString();
    return leftName.compare(rightName, Qt::CaseInsensitive) < 0;
}
