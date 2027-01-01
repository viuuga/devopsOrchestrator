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
    src/data/dbworker.h
    src/data/dbworker.cpp
    src/data/containerinfo.h
    src/data/scriptgroup.h
    src/data/scriptinfo.h

    src/services/system/servicestate.h
    src/services/system/servicemodel.h
    src/services/system/servicemodel.cpp
    src/services/system/servicefiltermodel.h
    src/services/system/servicefiltermodel.cpp
    src/services/system/servicelistcontroller.h
    src/services/system/servicelistcontroller.cpp
    src/services/system/systemctl.h
    src/services/system/systemctl.cpp
    src/services/process/commandrunner.h
    src/services/process/commandrunner.cpp
    src/services/process/sudosession.h
    src/services/process/sudosession.cpp
    src/services/system/systemctlparser.h
    src/services/system/systemctlparser.cpp
    src/services/system/systempoller.h
    src/services/system/systempoller.cpp
    src/services/system/serviceaction.h
    src/services/system/serviceaction.cpp
    src/services/system/servicedatabasereader.h
    src/services/system/servicedatabasereader.cpp
    src/services/system/systemstatewriter.h
    src/services/system/systemstatewriter.cpp
    src/services/system/servicemanager.h
    src/services/system/servicemanager.cpp
    src/services/system/servicesystemworker.h
    src/services/system/servicesystemworker.cpp
    src/services/scripts/scriptservice.h
    src/services/scripts/scriptservice.cpp
    src/services/scripts/scriptfilestore.h
    src/services/scripts/scriptfilestore.cpp
    src/services/scripts/scriptworker.h
    src/services/scripts/scriptworker.cpp
    src/services/containers/containerworker.h
    src/services/containers/containerworker.cpp
    src/services/containers/containerimageworker.h
    src/services/containers/containerimageworker.cpp
    src/services/containers/containerscriptworker.h
    src/services/containers/containerscriptworker.cpp
    src/services/containers/containerprocess.h
    src/services/containers/containerprocess.cpp
    src/services/containers/containerparser.h
    src/services/containers/containerparser.cpp
    src/services/containers/containerservice.h
    src/services/containers/containerservice.cpp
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
        qml/CommonElements/AppScrollBar.qml

        qml/Services/ServicesToolbar.qml
        qml/Services/StateFilterBar.qml
        qml/Services/ServiceListPanel.qml
        qml/Services/NotificationBanner.qml
        qml/Services/ServiceInfoCard.qml
        qml/Services/ServiceHistoryList.qml
        qml/Services/ServiceGroupListPanel.qml
        qml/Services/ServiceGroupDetailsPanel.qml
        qml/Services/CreateServiceGroupDialog.qml
        qml/Services/AddServicesToGroupDialog.qml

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
        qml/Containers/ContainerFileExplorer.qml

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

qt_generate_deploy_app_script(
    TARGET appproject_1
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
