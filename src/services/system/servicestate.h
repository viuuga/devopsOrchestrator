#pragma once

#include <QString>
#include <QVariantMap>

// Состояние службы в том виде, в котором оно хранится в таблице SERVICE
// и передаётся между фоновым потоком и интерфейсом.
//
// Это value object: он не знает ни о systemd, ни о базе данных и не хранит
// никаких ресурсов. Все производные признаки (доступные действия, ключ
// статуса, представление для QML) вычисляются из полей.
struct ServiceState
{
    QString unitName;
    QString description;
    QString loadState = QStringLiteral("not-loaded");
    QString activeState = QStringLiteral("inactive");
    QString subState = QStringLiteral("dead");
    QString unitFileState;
    int mainPid = 0;
    bool canStart = false;
    bool canStop = false;
    bool canReload = false;

    QString statusKey() const
    {
        return activeState + QLatin1Char('/') + subState;
    }

    bool isActive() const
    {
        return activeState == QLatin1String("active")
            || activeState == QLatin1String("activating")
            || activeState == QLatin1String("reloading");
    }

    bool isFailed() const
    {
        return activeState == QLatin1String("failed");
    }

    bool isStoppable() const
    {
        return isActive() || activeState == QLatin1String("deactivating");
    }

    // Пересчитывает canStart / canStop / canReload из текущего состояния.
    void refreshCapabilities()
    {
        canStart = !isActive()
                   && loadState != QLatin1String("not-found")
                   && !unitFileState.startsWith(QLatin1String("masked"));
        canStop = isStoppable();
        canReload = activeState == QLatin1String("active");
    }

    // Представление для QML. Держим его рядом с данными, чтобы у модели
    // и панели деталей не было двух разных списков полей.
    QVariantMap toVariantMap() const
    {
        QVariantMap info;
        info.insert(QStringLiteral("unitName"), unitName);
        info.insert(QStringLiteral("description"), description);
        info.insert(QStringLiteral("loadState"), loadState);
        info.insert(QStringLiteral("activeState"), activeState);
        info.insert(QStringLiteral("subState"), subState);
        info.insert(QStringLiteral("unitFileState"), unitFileState);
        info.insert(QStringLiteral("mainPid"), mainPid);
        info.insert(QStringLiteral("canStart"), canStart);
        info.insert(QStringLiteral("canStop"), canStop);
        info.insert(QStringLiteral("canReload"), canReload);
        info.insert(QStringLiteral("status"), statusKey());
        return info;
    }

    bool operator==(const ServiceState &other) const
    {
        return unitName == other.unitName
            && description == other.description
            && loadState == other.loadState
            && activeState == other.activeState
            && subState == other.subState
            && unitFileState == other.unitFileState
            && mainPid == other.mainPid
            && canStart == other.canStart
            && canStop == other.canStop
            && canReload == other.canReload;
    }

    bool operator!=(const ServiceState &other) const
    {
        return !(*this == other);
    }
};
