# Settings NG: Look, the theme and the colour in one place, on KDE's own tools (plasma-apply-lookandfeel,
# plasma-apply-colorscheme); KDE's pages stay, for all the themes and all the colour schemes
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui Widgets)
find_package(KNightTime ${PROJECT_DEP_VERSION} REQUIRED)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_nglook SOURCES nglook.cpp nglook.h themes.cpp themes.h lookundo.cpp lookundo.h
    # (how the running programs are told, and what things are called: as the history of the settings does)
    ${CMAKE_SOURCE_DIR}/history/tellers.cpp ${CMAKE_SOURCE_DIR}/history/tellers.h
    ${CMAKE_SOURCE_DIR}/pages/control/names.cpp ${CMAKE_SOURCE_DIR}/pages/control/names.h)
ng_use_common_qml(kcm_nglook)
target_include_directories(kcm_nglook PRIVATE ${CMAKE_SOURCE_DIR}/pages/control)
target_link_libraries(kcm_nglook PRIVATE
    ng_history
    Qt::Quick
    Qt::DBus
    Qt::Widgets
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::CoreAddons
    KF6::KCMUtilsQuick
    KNightTime
)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
