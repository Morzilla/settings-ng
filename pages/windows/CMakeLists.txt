# Settings NG: how windows, desktops and corners behave, on KWin's own settings (kwinrc, kdeglobals) and, for the
# desktops, on KWin itself; KDE's pages stay, for the rest
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

# (the keys of a shortcut, by name, as on the page "Accessibility")
set(windows_logic rules.cpp rules.h edges.cpp edges.h effects.cpp effects.h layouts.cpp layouts.h ../access/settings.cpp ../access/settings.h)
kcmutils_add_qml_kcm(kcm_ngwindows SOURCES ngwindows.cpp ngwindows.h kwinlink.cpp kwinlink.h ${windows_logic})
ng_use_common_qml(kcm_ngwindows)
# (a choice among pictures as on the page "Look"; the chips and the keys of the page "Screen lock")
qt_add_resources(kcm_ngwindows "nglook_kcm_ngwindows" PREFIX "/kcm/kcm_ngwindows" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Choice.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngwindows "nglock_kcm_ngwindows" PREFIX "/kcm/kcm_ngwindows" BASE "${CMAKE_SOURCE_DIR}/pages/lock/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/lock/ui/Chips.qml" "${CMAKE_SOURCE_DIR}/pages/lock/ui/KeyCaps.qml")
target_link_libraries(kcm_ngwindows PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::I18n KF6::KCMUtilsQuick)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
