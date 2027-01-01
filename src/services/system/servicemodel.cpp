#include "services/system/servicemodel.h"

ServiceModel::ServiceModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int ServiceModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_entries.size();
}

QVariant ServiceModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size())
        return QVariant();

    const Entry &entry = m_entries.at(index.row());

    switch (role) {
    case UnitNameRole:
        return entry.unitName;
    case DescriptionRole:
        return entry.description;
    case LoadStateRole:
        return entry.loadState;
    case ActiveStateRole:
        return entry.activeState;
    case SubStateRole:
        return entry.subState;
    case UnitFileStateRole:
        return entry.unitFileState;
    case MainPidRole:
        return entry.mainPid;
    case CanStartRole:
        return entry.canStart;
    case CanStopRole:
        return entry.canStop;
    case CanReloadRole:
        return entry.canReload;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> ServiceModel::roleNames() const
{
    return {
        {UnitNameRole, QByteArrayLiteral("unitName")},
        {DescriptionRole, QByteArrayLiteral("description")},
        {LoadStateRole, QByteArrayLiteral("loadState")},
        {ActiveStateRole, QByteArrayLiteral("activeState")},
        {SubStateRole, QByteArrayLiteral("subState")},
        {UnitFileStateRole, QByteArrayLiteral("unitFileState")},
        {MainPidRole, QByteArrayLiteral("mainPid")},
        {CanStartRole, QByteArrayLiteral("canStart")},
        {CanStopRole, QByteArrayLiteral("canStop")},
        {CanReloadRole, QByteArrayLiteral("canReload")}
    };
}

void ServiceModel::setEntries(const QVector<Entry> &entries)
{
    bool sameUnits = entries.size() == m_entries.size();
    if (sameUnits) {
        for (int i = 0; i < entries.size(); ++i) {
            if (entries.at(i).unitName != m_entries.at(i).unitName) {
                sameUnits = false;
                break;
            }
        }
    }

    if (sameUnits) {
        int firstChanged = -1;
        int lastChanged = -1;
        for (int i = 0; i < entries.size(); ++i) {
            if (!(entries.at(i) == m_entries.at(i))) {
                if (firstChanged < 0)
                    firstChanged = i;
                lastChanged = i;
            }
        }
        m_entries = entries;
        if (firstChanged >= 0)
            emit dataChanged(index(firstChanged), index(lastChanged));
        return;
    }

    beginResetModel();
    m_entries = entries;
    rebuildIndex();
    endResetModel();
}

bool ServiceModel::contains(const QString &unitName) const
{
    return m_index.contains(unitName);
}

ServiceModel::Entry ServiceModel::entry(const QString &unitName) const
{
    const auto it = m_index.constFind(unitName);
    return it == m_index.constEnd() ? Entry() : m_entries.at(it.value());
}

void ServiceModel::rebuildIndex()
{
    m_index.clear();
    m_index.reserve(m_entries.size());
    for (int i = 0; i < m_entries.size(); ++i)
        m_index.insert(m_entries.at(i).unitName, i);
}
