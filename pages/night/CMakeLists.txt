# Settings NG: Night light, on what KWin says of it (org.kde.KWin.NightLight) and on the hours of KDE's day and night
# service (org.kde.NightTime); KDE's two pages stay, as the advanced ones
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus)
find_package(KNightTime ${PROJECT_DEP_VERSION} REQUIRED)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngnight SOURCES ngnight.cpp ngnight.h kwinlight.cpp kwinlight.h nightrules.cpp nightrules.h trial.cpp trial.h)
ng_use_common_qml(kcm_ngnight)
# (a choice among pictures, as on the page "Look")
qt_add_resources(kcm_ngnight "nglook_kcm_ngnight" PREFIX "/kcm/kcm_ngnight" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Choice.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
target_link_libraries(kcm_ngnight PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick KNightTime)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
