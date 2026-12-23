# Settings NG: Screen lock, on KDE's own settings of the lock (kscreenlockerrc); KDE's page stays, for the picture, the
# clock and the keys
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)
find_package(KF6 REQUIRED COMPONENTS KirigamiPlatform)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_nglock SOURCES nglock.cpp nglock.h locksettings.cpp locksettings.h lockfacts.cpp lockfacts.h
    # (when the screen goes off and the computer sleeps: the same reading as the page "Power & battery")
    ${CMAKE_SOURCE_DIR}/pages/power/powersettings.cpp ${CMAKE_SOURCE_DIR}/pages/power/powersettings.h
    # (the theme's own wallpaper: the same as the page "Look")
    ${CMAKE_SOURCE_DIR}/pages/look/themes.cpp ${CMAKE_SOURCE_DIR}/pages/look/themes.h)
ng_use_common_qml(kcm_nglock)
# (the button that does something, as on the page "Look")
qt_add_resources(kcm_nglock "nglook_kcm_nglock" PREFIX "/kcm/kcm_nglock" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/MainButton.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
target_include_directories(kcm_nglock PRIVATE ${CMAKE_SOURCE_DIR}/pages/power ${CMAKE_SOURCE_DIR}/pages/look)
target_link_libraries(kcm_nglock PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::ConfigGui KF6::CoreAddons KF6::KCMUtilsQuick KF6::KirigamiPlatform KF6::Service)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
