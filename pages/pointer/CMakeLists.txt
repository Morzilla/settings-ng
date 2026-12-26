# Settings NG: Mouse & touchpad, on what KWin says of the pointing devices (org.kde.KWin.InputDevice); KDE's two pages
# stay, as the advanced ones
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngpointer SOURCES ngpointer.cpp ngpointer.h devices.cpp devices.h)
ng_use_common_qml(kcm_ngpointer)
ng_use_computer_parts(kcm_ngpointer)
# (a choice among pictures, as on the page "Look")
qt_add_resources(kcm_ngpointer "nglook_kcm_ngpointer" PREFIX "/kcm/kcm_ngpointer" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Choice.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
target_compile_definitions(kcm_ngpointer PRIVATE NG_LIBEXECDIR="${KDE_INSTALL_FULL_LIBEXECDIR}")
target_link_libraries(kcm_ngpointer PRIVATE Qt::Quick Qt::DBus KF6::CoreAddons KF6::KCMUtilsQuick)

# what gives a pointer back if nobody answers, or if the page is no longer there
add_executable(ng-settings-pointer-guard guard.cpp)
target_link_libraries(ng-settings-pointer-guard PRIVATE Qt::Core Qt::DBus KF6::ConfigCore)
install(TARGETS ng-settings-pointer-guard DESTINATION ${KDE_INSTALL_LIBEXECDIR})

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
