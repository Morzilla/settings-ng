# Settings NG: Wi-Fi & networks, on NetworkManagerQt and on what Plasma's own module (org.kde.plasma.networkmanagement)
# does; KDE's full page stays, as the advanced one
find_package(KF6 REQUIRED COMPONENTS NetworkManagerQt)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngnetwork SOURCES ngnetwork.cpp ngnetwork.h nearby.cpp nearby.h unproven.cpp unproven.h)
ng_use_common_qml(kcm_ngnetwork)
ng_use_computer_parts(kcm_ngnetwork)
target_link_libraries(kcm_ngnetwork PRIVATE Qt::Quick Qt::DBus KF6::CoreAddons KF6::KCMUtilsQuick KF6::NetworkManagerQt)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
