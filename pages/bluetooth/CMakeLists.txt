# Settings NG: Bluetooth, on BlueZ itself (its D-Bus interface); KDE's full page stays, as the advanced one
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngbluetooth SOURCES ngbluetooth.cpp ngbluetooth.h devices.cpp devices.h pairingagent.cpp pairingagent.h)
ng_use_common_qml(kcm_ngbluetooth)
ng_use_computer_parts(kcm_ngbluetooth)
# (what is something to listen from: the guided path for headphones has it already, with its tests)
qt_add_resources(kcm_ngbluetooth "headphones_kcm_ngbluetooth" PREFIX "/kcm/kcm_ngbluetooth" BASE "${CMAKE_SOURCE_DIR}/home/ui"
    FILES "${CMAKE_SOURCE_DIR}/home/ui/headphones.mjs")
target_link_libraries(kcm_ngbluetooth PRIVATE Qt::Quick Qt::DBus KF6::CoreAddons KF6::KCMUtilsQuick)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
