# Settings NG: the sound page of the mock-up of 2026-12-21, on Plasma's own audio module (org.kde.plasma.private.volume);
# KDE's full page stays, as the advanced one
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Canberra REQUIRED IMPORTED_TARGET libcanberra)

kcmutils_add_qml_kcm(kcm_ngsound SOURCES ngsound.cpp soundthemes.cpp soundthemes.h soundplayer.cpp soundplayer.h systemsounds.cpp systemsounds.h)
ng_use_common_qml(kcm_ngsound)
# (the chips of the page "Screen lock", in the colours of the page "Look")
ng_borrow_qml(kcm_ngsound ${CMAKE_SOURCE_DIR}/pages/look/ui Tones.qml)
ng_borrow_qml(kcm_ngsound ${CMAKE_SOURCE_DIR}/pages/lock/ui Chips.qml)
# (the line that opens what is under it, of the page "Screens"; the short lists of the page "Power")
ng_borrow_qml(kcm_ngsound ${CMAKE_SOURCE_DIR}/pages/screens/ui Fold.qml)
ng_borrow_qml(kcm_ngsound ${CMAKE_SOURCE_DIR}/pages/power/ui Pick.qml)
# (the thick sliders of the home)
ng_borrow_qml(kcm_ngsound ${CMAKE_SOURCE_DIR}/home/ui ThickSlider.qml HomeLook.qml Glow.qml FocusRing.qml)
target_link_libraries(kcm_ngsound PRIVATE PkgConfig::Canberra Qt::Quick KF6::ConfigCore KF6::CoreAddons KF6::KCMUtilsQuick)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
