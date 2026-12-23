# Settings NG: Start & session, on the files that systemd and Plasma read at login (the autostart folders, ksmserverrc);
# KDE's two pages stay, for the rest
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

set(session_logic shapes.cpp shapes.h commands.cpp commands.h parts.cpp parts.h entries.cpp entries.h sessionrules.cpp sessionrules.h units.cpp units.h)
kcmutils_add_qml_kcm(kcm_ngsession SOURCES ngsession.cpp ngsession.h ${session_logic})
ng_use_common_qml(kcm_ngsession)
# (a choice among pictures as on the page "Look"; the chips of the page "Screen lock")
qt_add_resources(kcm_ngsession "nglook_kcm_ngsession" PREFIX "/kcm/kcm_ngsession" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Choice.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/MainButton.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngsession "nglock_kcm_ngsession" PREFIX "/kcm/kcm_ngsession" BASE "${CMAKE_SOURCE_DIR}/pages/lock/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/lock/ui/Chips.qml")
target_link_libraries(kcm_ngsession PRIVATE ng_history Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick KF6::Service)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
