#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QQuickWindow>
#include <QDebug>

#include "config/envloader.h"
#include "services/containers/containerservice.h"
#include "services/scripts/scriptservice.h"
#include "services/system/servicemanager.h"
#include "services/process/sudosession.h"

int main(int argc, char *argv[])
{
    qputenv("QSG_RENDER_LOOP", "basic");
    QQuickWindow::setDefaultAlphaBuffer(true);

    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("DevOpsOrchestrator"));
    QCoreApplication::setOrganizationName(QStringLiteral("DevOpsOrchestrator"));

    const QString environmentFile = EnvLoader::loadDefault();
    if (!environmentFile.isEmpty())
        qInfo().noquote() << "Configuration loaded from" << environmentFile;

    // Пароль sudo на текущую сессию. Должен пережить сервисы, поэтому
    // создаётся раньше них и уничтожается последним.
    SudoSession sudoSession;

    ServiceManager serviceManager;
    ScriptService scriptService;
    ContainerService containerService;

    if (serviceManager.databaseAvailable()) {
        qInfo().noquote() << "PostgreSQL history enabled:"
                          << serviceManager.databaseName();
    } else {
        qWarning().noquote() << "PostgreSQL history unavailable:"
                             << serviceManager.databaseError();
    }

    qInfo().noquote() << "Script directory:" << scriptService.scriptDirectory();

    QQuickView view;
    view.resize(1180, 760);
    view.rootContext()->setContextProperty(QStringLiteral("serviceManager"),
                                           &serviceManager);
    view.rootContext()->setContextProperty(QStringLiteral("scriptService"),
                                           &scriptService);
    view.rootContext()->setContextProperty(QStringLiteral("containerService"),
                                           &containerService);
    view.rootContext()->setContextProperty(QStringLiteral("sudoSession"),
                                           &sudoSession);
    view.setSource(QUrl("qrc:/Main.qml"));
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setFlags(Qt::FramelessWindowHint);
    view.setColor(Qt::transparent);
    view.setMinimumSize(QSize(820, 560));
    view.show();

    return app.exec();
}
