cmake_minimum_required(VERSION 3.16)

project(project_1 VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Quick Sql)

qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(appproject_1
    main.cpp

    src/config/appconfig.h
    src/config/appconfig.cpp
    src/config/envloader.h
    src/config/envloader.cpp

    src/data/databasesession.h
    src/data/databasesession.cpp
    src/data/databasetransaction.h
    src/data/databasetransaction.cpp
    src/data/databasemigrator.h
    src/data/databasemigrator.cpp
    src/data/dbworker.h
    src/data/dbworker.cpp
    src/data/containerinfo.h
    src/data/scriptgroup.h
    src/data/scriptinfo.h

    src/services/servicestate.h
    src/services/servicemodel.h
    src/services/servicemodel.cpp
    src/services/servicefiltermodel.h
    src/services/servicefiltermodel.cpp
    src/services/servicelistcontroller.h
    src/services/servicelistcontroller.cpp
    src/services/systemctl.h
    src/services/systemctl.cpp
    src/services/commandrunner.h
    src/services/commandrunner.cpp
    src/services/sudosession.h
    src/services/sudosession.cpp
    src/services/systemctlparser.h
    src/services/systemctlparser.cpp
    src/services/systempoller.h
    src/services/systempoller.cpp
    src/services/serviceaction.h
    src/services/serviceaction.cpp
    src/services/servicedatabasereader.h
    src/services/servicedatabasereader.cpp
    src/services/systemstatewriter.h
    src/services/systemstatewriter.cpp
    src/services/servicemanager.h
    src/services/servicemanager.cpp
    src/services/servicesystemworker.h
    src/services/servicesystemworker.cpp
    src/services/scriptservice.h
    src/services/scriptservice.cpp
    src/services/scriptworker.h
    src/services/scriptworker.cpp
    src/services/containerworker.h
    src/services/containerworker.cpp
    src/services/containerservice.h
    src/services/containerservice.cpp
)

# Каталог проекта: в него по умолчанию сохраняются файлы скриптов.
# Переопределяется переменной окружения DEVOPS_SCRIPT_DIR.
target_compile_definitions(appproject_1 PRIVATE
    "DEVOPS_PROJECT_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}\""
)

target_include_directories(appproject_1 PRIVATE src)

qt_add_resources(appproject_1 "app"
    PREFIX "/"
    FILES
        Main.qml

        Constants/Colors.qml
        Constants/ServiceState.qml
        Constants/ButtonToolbarWindowActions.qml
        Constants/SizeConsts.qml
        Constants/StringConsts.qml
        Constants/qmldir

        qml/CommonElements/ButtonNewPage.qml
        qml/CommonElements/ButtonToolbarWindow.qml
        qml/CommonElements/ActionButton.qml
        qml/CommonElements/SearchField.qml
        qml/CommonElements/InputField.qml
        qml/CommonElements/ServiceDelegate.qml
        qml/CommonElements/SudoPasswordDialog.qml

        qml/Services/ServicesToolbar.qml
        qml/Services/StateFilterBar.qml
        qml/Services/ServiceListPanel.qml
        qml/Services/NotificationBanner.qml
        qml/Services/ServiceInfoCard.qml
        qml/Services/ServiceHistoryList.qml

        qml/Scripts/GroupListPanel.qml
        qml/Scripts/ScriptListPanel.qml
        qml/Scripts/GroupDelegate.qml
        qml/Scripts/ScriptDelegate.qml
        qml/Scripts/CreateGroupDialog.qml
        qml/Scripts/CreateScriptDialog.qml
        qml/Scripts/ScriptDetailsPage.qml

        qml/Containers/ContainerDelegate.qml
        qml/Containers/CreateContainerDialog.qml
        qml/Containers/ContainerDetailsPage.qml

        qml/Pages/HomePage.qml
        qml/Pages/ServicesPage.qml
        qml/Pages/ServiceDetailsPanel.qml
        qml/Pages/ScriptsPage.qml
        qml/Pages/ContainersPage.qml

        qml/WindowComponents/TopWindowToolbar.qml
        qml/WindowComponents/WindowResizebleItem.qml
)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appproject_1 PROPERTIES
#    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appproject_1
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

target_link_libraries(appproject_1
    PRIVATE Qt6::Quick Qt6::Sql
)

include(GNUInstallDirs)
install(TARGETS appproject_1
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
