# Settings NG: Keyboard, on KDE's own settings of it (kxkbrc, kcminputrc) and on what KWin says of its layouts
# (org.kde.keyboard); KDE's page stays, as the advanced one
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)
find_package(PkgConfig REQUIRED)
# (the list of the layouts, and the keymaps KWin makes of them)
pkg_check_modules(XkbCommon REQUIRED IMPORTED_TARGET xkbcommon>=1.10 xkbregistry)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngkeyboard SOURCES ngkeyboard.cpp ngkeyboard.h keyrules.cpp keyrules.h kwinkeyboard.cpp kwinkeyboard.h
    layouts.cpp layouts.h keymap.cpp keymap.h)
ng_use_common_qml(kcm_ngkeyboard)
# (the button that does something, as on the page "Look"; one value out of a few and the keys drawn, as on "Screen lock")
qt_add_resources(kcm_ngkeyboard "nglook_kcm_ngkeyboard" PREFIX "/kcm/kcm_ngkeyboard" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/MainButton.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngkeyboard "nglock_kcm_ngkeyboard" PREFIX "/kcm/kcm_ngkeyboard" BASE "${CMAKE_SOURCE_DIR}/pages/lock/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/lock/ui/Chips.qml" "${CMAKE_SOURCE_DIR}/pages/lock/ui/KeyCaps.qml")
target_link_libraries(kcm_ngkeyboard PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick PkgConfig::XkbCommon)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
