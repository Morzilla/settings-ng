# Settings NG: the sound page of the mock-up of 2026-12-21, on Plasma's own audio module (org.kde.plasma.private.volume);
# KDE's full page stays, as the advanced one
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Canberra REQUIRED IMPORTED_TARGET libcanberra)

kcmutils_add_qml_kcm(kcm_ngsound SOURCES ngsound.cpp soundthemes.cpp soundthemes.h soundplayer.cpp soundplayer.h systemsounds.cpp systemsounds.h)
ng_use_common_qml(kcm_ngsound)
# (the chips of the page "Screen lock", in the colours of the page "Look")
qt_add_resources(kcm_ngsound "nglook_kcm_ngsound" PREFIX "/kcm/kcm_ngsound" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngsound "nglock_kcm_ngsound" PREFIX "/kcm/kcm_ngsound" BASE "${CMAKE_SOURCE_DIR}/pages/lock/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/lock/ui/Chips.qml")
# (the line that opens what is under it, of the page "Screens"; the short lists of the page "Power")
qt_add_resources(kcm_ngsound "ngscreens_kcm_ngsound" PREFIX "/kcm/kcm_ngsound" BASE "${CMAKE_SOURCE_DIR}/pages/screens/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/screens/ui/Fold.qml")
qt_add_resources(kcm_ngsound "ngpower_kcm_ngsound" PREFIX "/kcm/kcm_ngsound" BASE "${CMAKE_SOURCE_DIR}/pages/power/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/power/ui/Pick.qml")
# (the thick sliders of the home)
qt_add_resources(kcm_ngsound "nghome_kcm_ngsound" PREFIX "/kcm/kcm_ngsound" BASE "${CMAKE_SOURCE_DIR}/home/ui"
    FILES "${CMAKE_SOURCE_DIR}/home/ui/ThickSlider.qml" "${CMAKE_SOURCE_DIR}/home/ui/HomeLook.qml" "${CMAKE_SOURCE_DIR}/home/ui/Glow.qml"
    "${CMAKE_SOURCE_DIR}/home/ui/FocusRing.qml")
target_link_libraries(kcm_ngsound PRIVATE PkgConfig::Canberra Qt::Quick KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
