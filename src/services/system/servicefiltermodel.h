#pragma once

#include <QSortFilterProxyModel>
#include <QString>

class ServiceModel;

class ServiceFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(QString stateFilter READ stateFilter WRITE setStateFilter NOTIFY stateFilterChanged)

public:
    explicit ServiceFilterModel(QObject *parent = nullptr);

    void setServiceModel(ServiceModel *model);

    QString searchText() const;
    void setSearchText(const QString &text);

    QString stateFilter() const;
    void setStateFilter(const QString &filter);

signals:
    void searchTextChanged();
    void stateFilterChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    void invalidateRows();

    QString m_searchText;
    QString m_trimmedSearch;
    QString m_stateFilter = QStringLiteral("all");
};
