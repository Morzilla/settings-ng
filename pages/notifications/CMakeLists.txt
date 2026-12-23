# Settings NG: Notifications, on KDE's own settings (plasmanotifyrc); KDE's page stays, for the kinds of events, the sounds
# and the key
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngnotifications SOURCES ngnotifications.cpp ngnotifications.h silence.cpp silence.h notifysettings.cpp notifysettings.h senders.cpp senders.h
    # (questions on the bus that nobody waits for: as on the page "Power & battery")
    ${CMAKE_SOURCE_DIR}/pages/power/powersettings.cpp ${CMAKE_SOURCE_DIR}/pages/power/powersettings.h)
ng_use_common_qml(kcm_ngnotifications)
# (the button that does something, as on the page "Look", and the values in sight, as on the page "Screen lock")
qt_add_resources(kcm_ngnotifications "nglook_kcm_ngnotifications" PREFIX "/kcm/kcm_ngnotifications" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/MainButton.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngnotifications "nglock_kcm_ngnotifications" PREFIX "/kcm/kcm_ngnotifications" BASE "${CMAKE_SOURCE_DIR}/pages/lock/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/lock/ui/Chips.qml")
target_include_directories(kcm_ngnotifications PRIVATE ${CMAKE_SOURCE_DIR}/pages/power)
target_link_libraries(kcm_ngnotifications PRIVATE Qt::Quick Qt::DBus KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick KF6::Service)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
