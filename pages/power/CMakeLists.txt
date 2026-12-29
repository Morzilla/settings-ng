# Settings NG: Power & battery, on what UPower and PowerDevil say and on PowerDevil's own settings; KDE's full page stays,
# as the advanced one
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus)
find_package(KF6 REQUIRED COMPONENTS KirigamiPlatform)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngpower SOURCES ngpower.cpp ngpower.h batteries.cpp batteries.h powersettings.cpp powersettings.h reloader.cpp reloader.h)
ng_use_common_qml(kcm_ngpower)
ng_use_computer_parts(kcm_ngpower)
target_link_libraries(kcm_ngpower PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick KF6::KirigamiPlatform KF6::Service)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
