# Settings NG: its first page, a module of its own (in place of KDE's Quick Settings)
find_package(PlasmaActivitiesStats ${PROJECT_DEP_VERSION} REQUIRED)
find_package(KF6 REQUIRED COMPONENTS KCMUtils)
find_package(KF6Screen ${PROJECT_DEP_VERSION} REQUIRED)
find_package(KNightTime ${PROJECT_DEP_VERSION} REQUIRED)

include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngsettingshome SOURCES nghome.cpp nghome.h reading.cpp reading.h
    secondscreen.cpp secondscreen.h batterysaver.cpp batterysaver.h
    computer.cpp computer.h netlink.cpp netlink.h brightness.cpp brightness.h nightlight.cpp nightlight.h attention.cpp attention.h
    recentchanges.cpp recentchanges.h toppages.cpp toppages.h pagevalues.cpp pagevalues.h
    # (PowerDevil's settings: the same reading and writing as the page "Power & battery")
    ${CMAKE_SOURCE_DIR}/pages/power/powersettings.cpp ${CMAKE_SOURCE_DIR}/pages/power/powersettings.h
    # (and what UPower says of the batteries)
    ${CMAKE_SOURCE_DIR}/pages/power/batteries.cpp ${CMAKE_SOURCE_DIR}/pages/power/batteries.h
    # (what KWin says of the night light, and its settings: as the page "Night light")
    ${CMAKE_SOURCE_DIR}/pages/night/kwinlight.cpp ${CMAKE_SOURCE_DIR}/pages/night/kwinlight.h
    ${CMAKE_SOURCE_DIR}/pages/night/nightrules.cpp ${CMAKE_SOURCE_DIR}/pages/night/nightrules.h
    # ("do not disturb": the same as the page "Notifications")
    ${CMAKE_SOURCE_DIR}/pages/notifications/silence.cpp ${CMAKE_SOURCE_DIR}/pages/notifications/silence.h
    ${CMAKE_SOURCE_DIR}/pages/notifications/notifysettings.cpp ${CMAKE_SOURCE_DIR}/pages/notifications/notifysettings.h
    # (what there is to look at: the same checks as the page "Check-up")
    ${CMAKE_SOURCE_DIR}/pages/control/checks.cpp ${CMAKE_SOURCE_DIR}/pages/control/checks.h
    # (and the history of the settings, in the same words)
    ${CMAKE_SOURCE_DIR}/pages/control/changes.cpp ${CMAKE_SOURCE_DIR}/pages/control/changes.h
    ${CMAKE_SOURCE_DIR}/pages/control/names.cpp ${CMAKE_SOURCE_DIR}/pages/control/names.h
    # (light, dark or automatic: the same choice as the page "Look")
    ${CMAKE_SOURCE_DIR}/pages/look/themes.cpp ${CMAKE_SOURCE_DIR}/pages/look/themes.h
    ${CMAKE_SOURCE_DIR}/pages/look/lookundo.cpp ${CMAKE_SOURCE_DIR}/pages/look/lookundo.h)
ng_use_common_qml(kcm_ngsettingshome)
ng_use_computer_parts(kcm_ngsettingshome)
ng_use_screen_names(kcm_ngsettingshome)
# (what a Bluetooth device is, to the eye: the page "Bluetooth" has it already, with its tests)
qt_add_resources(kcm_ngsettingshome "kinds_kcm_ngsettingshome" PREFIX "/kcm/kcm_ngsettingshome" BASE "${CMAKE_SOURCE_DIR}/pages/bluetooth/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/bluetooth/ui/kinds.mjs")
target_include_directories(kcm_ngsettingshome PRIVATE ${CMAKE_SOURCE_DIR}/app ${CMAKE_BINARY_DIR}/app ${CMAKE_SOURCE_DIR}/pages/control ${CMAKE_SOURCE_DIR}/pages/look ${CMAKE_SOURCE_DIR}/pages/power
    ${CMAKE_SOURCE_DIR}/pages/night ${CMAKE_SOURCE_DIR}/pages/notifications)
target_link_libraries(kcm_ngsettingshome PRIVATE
    ng_history
    Qt::Quick
    Qt::DBus
    KF6::I18n
    KF6::KCMUtilsQuick
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::CoreAddons
    KF6::KCMUtils
    KF6::Service
    KF6::Screen
    KNightTime
    Plasma::ActivitiesStats
)
target_compile_definitions(kcm_ngsettingshome PRIVATE -DPROJECT_VERSION="${PROJECT_VERSION}")

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
