#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QString>
#include <QVariant>
#include <QVector>

#include "services/system/servicestate.h"

// Модель списка служб. Отвечает только за представление QVector<ServiceState>
// в виде QAbstractListModel — без таймеров, SQL и systemctl.
class ServiceModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        UnitNameRole = Qt::UserRole + 1,
        DescriptionRole,
        LoadStateRole,
        ActiveStateRole,
        SubStateRole,
        UnitFileStateRole,
        MainPidRole,
        CanStartRole,
        CanStopRole,
        CanReloadRole
    };
    Q_ENUM(Role)

    using Entry = ServiceState;

    explicit ServiceModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setEntries(const QVector<Entry> &entries);
    bool contains(const QString &unitName) const;
    Entry entry(const QString &unitName) const;

private:
    void rebuildIndex();

    QVector<Entry> m_entries;
    QHash<QString, int> m_index;
};
