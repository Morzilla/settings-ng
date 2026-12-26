# Settings NG: "Check-up", how the computer is doing, and the history of the settings that changed (see history/)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngcontrol SOURCES ngcontrol.cpp ngcontrol.h checks.cpp checks.h changes.cpp changes.h names.cpp names.h)
ng_use_common_qml(kcm_ngcontrol)
# (whether it has a battery, for the words)
ng_use_computer_parts(kcm_ngcontrol)
target_include_directories(kcm_ngcontrol PRIVATE ${CMAKE_SOURCE_DIR}/app ${CMAKE_BINARY_DIR}/app)
target_link_libraries(kcm_ngcontrol PRIVATE
    ng_history
    Qt::Quick
    Qt::DBus
    KF6::ConfigCore
    KF6::CoreAddons
    KF6::KCMUtils
    KF6::KCMUtilsQuick
    KF6::Service
)
# where the service's unit is, seen from this plugin: it holds wherever the whole lot is installed
file(RELATIVE_PATH NG_UNIT_FROM_PLUGIN
    "${KDE_INSTALL_FULL_PLUGINDIR}/plasma/kcms/systemsettings"
    "${KDE_INSTALL_FULL_SYSTEMDUSERUNITDIR}/ng-settings-history.service")
target_compile_definitions(kcm_ngcontrol PRIVATE -DNG_UNIT_FROM_PLUGIN="${NG_UNIT_FROM_PLUGIN}")

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
