# Settings NG: Accessibility, on what KWin does to the screen and the keys (its effects, kwinrc and kaccessrc) and on
# KDE's screen reader service; KDE's page stays, for the rest
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

set(access_logic settings.cpp settings.h sight.cpp sight.h reader.cpp reader.h)
kcmutils_add_qml_kcm(kcm_ngaccess SOURCES ngaccess.cpp ngaccess.h ${access_logic})
ng_use_common_qml(kcm_ngaccess)
ng_use_computer_parts(kcm_ngaccess)
# (a choice among pictures as on the page "Look"; the chips and the keys of the page "Screen lock")
qt_add_resources(kcm_ngaccess "nglook_kcm_ngaccess" PREFIX "/kcm/kcm_ngaccess" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Choice.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngaccess "nglock_kcm_ngaccess" PREFIX "/kcm/kcm_ngaccess" BASE "${CMAKE_SOURCE_DIR}/pages/lock/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/lock/ui/Chips.qml" "${CMAKE_SOURCE_DIR}/pages/lock/ui/KeyCaps.qml")
target_compile_definitions(kcm_ngaccess PRIVATE NG_LIBEXECDIR="${KDE_INSTALL_FULL_LIBEXECDIR}")
target_link_libraries(kcm_ngaccess PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick)

# what puts the screen back if nobody answers, or if the page is no longer there
add_executable(ng-settings-access-guard guard.cpp ${access_logic})
target_link_libraries(ng-settings-access-guard PRIVATE Qt::Core Qt::Gui Qt::DBus KF6::ConfigCore)
install(TARGETS ng-settings-access-guard DESTINATION ${KDE_INSTALL_LIBEXECDIR})

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
