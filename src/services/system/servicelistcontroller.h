#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QVector>

#include "services/system/servicestate.h"

class QAbstractItemModel;
class ServiceFilterModel;
class ServiceModel;

// Состояние списка служб для интерфейса: модель, фильтр, поиск, счётчики.
//
// ServiceManager больше не хранит одновременно модель, прокси, кэш служб и
// счётчики — этим занимается один специализированный класс.
class ServiceListController : public QObject
{
    Q_OBJECT

public:
    explicit ServiceListController(QObject *parent = nullptr);

    QAbstractItemModel *model();

    const QVector<ServiceState> &services() const;
    bool apply(const QVector<ServiceState> &services);

    int serviceCount() const;
    int activeCount() const;
    int failedCount() const;

    bool contains(const QString &unitName) const;
    QVariantMap serviceInfo(const QString &unitName) const;

    QString searchText() const;
    void setSearchText(const QString &text);

    QString stateFilter() const;
    void setStateFilter(const QString &filter);

signals:
    void servicesUpdated();
    void countersChanged();
    void searchTextChanged();
    void stateFilterChanged();

private:
    void updateCounters();

    ServiceModel *m_model = nullptr;
    ServiceFilterModel *m_filter = nullptr;
    QVector<ServiceState> m_services;
    int m_activeCount = 0;
    int m_failedCount = 0;
};
