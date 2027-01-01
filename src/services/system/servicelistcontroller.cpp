#include "services/system/servicelistcontroller.h"

#include <QAbstractItemModel>

#include "services/system/servicefiltermodel.h"
#include "services/system/servicemodel.h"

ServiceListController::ServiceListController(QObject *parent)
    : QObject(parent)
    , m_model(new ServiceModel(this))
    , m_filter(new ServiceFilterModel(this))
{
    m_filter->setServiceModel(m_model);

    connect(m_filter, &ServiceFilterModel::searchTextChanged,
            this, &ServiceListController::searchTextChanged);
    connect(m_filter, &ServiceFilterModel::stateFilterChanged,
            this, &ServiceListController::stateFilterChanged);
}

QAbstractItemModel *ServiceListController::model()
{
    return m_filter;
}

const QVector<ServiceState> &ServiceListController::services() const
{
    return m_services;
}

bool ServiceListController::apply(const QVector<ServiceState> &services)
{
    if (m_services == services)
        return false;

    const int oldCount = m_services.size();
    m_services = services;
    m_model->setEntries(services);

    const int oldActive = m_activeCount;
    const int oldFailed = m_failedCount;
    updateCounters();

    if (oldCount != m_services.size() || oldActive != m_activeCount || oldFailed != m_failedCount)
        emit countersChanged();

    emit servicesUpdated();
    return true;
}

int ServiceListController::serviceCount() const
{
    return m_services.size();
}

int ServiceListController::activeCount() const
{
    return m_activeCount;
}

int ServiceListController::failedCount() const
{
    return m_failedCount;
}

bool ServiceListController::contains(const QString &unitName) const
{
    return m_model->contains(unitName);
}

QVariantMap ServiceListController::serviceInfo(const QString &unitName) const
{
    if (!m_model->contains(unitName))
        return {};

    return m_model->entry(unitName).toVariantMap();
}

QString ServiceListController::searchText() const
{
    return m_filter->searchText();
}

void ServiceListController::setSearchText(const QString &text)
{
    m_filter->setSearchText(text);
}

QString ServiceListController::stateFilter() const
{
    return m_filter->stateFilter();
}

void ServiceListController::setStateFilter(const QString &filter)
{
    m_filter->setStateFilter(filter);
}

void ServiceListController::updateCounters()
{
    m_activeCount = 0;
    m_failedCount = 0;
    for (const ServiceState &service : m_services) {
        if (service.activeState == QLatin1String("active"))
            ++m_activeCount;
        if (service.isFailed())
            ++m_failedCount;
    }
}
