# Settings NG: Default apps, on the same files as KDE's page (mimeapps.list, kdeglobals); KDE's pages stay, for phone
# numbers, maps, archives and for the kinds of file one by one
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Gui)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)

kcmutils_add_qml_kcm(kcm_ngapps SOURCES ngapps.cpp ngapps.h uses.cpp uses.h associations.cpp associations.h)
ng_use_common_qml(kcm_ngapps)
# (the accent for what marks a choice, as on the page "Look")
qt_add_resources(kcm_ngapps "nglook_kcm_ngapps" PREFIX "/kcm/kcm_ngapps" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
target_link_libraries(kcm_ngapps PRIVATE ng_history Qt::Quick KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick KF6::Service)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
