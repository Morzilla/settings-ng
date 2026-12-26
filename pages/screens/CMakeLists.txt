add_definitions(-DTRANSLATION_DOMAIN=\"kcm_kscreen\")

# Settings NG: Screens. What a screen can do and how it is changed is KDE's page (kscreen 6.8.4, kcm/ and common/: the model,
# the config handler); the page, what acts at once, the trial and the undo are our own.
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS DBus Gui)
find_package(KF6Screen REQUIRED)
include(${CMAKE_SOURCE_DIR}/pages/common/NgCommon.cmake)
add_subdirectory(common)
kcmutils_add_qml_kcm(kcm_ngscreens)

target_sources(kcm_ngscreens PRIVATE
    config_handler.cpp config_handler.h
    kcm.cpp kcm.h
    output_model.cpp output_model.h
    places.cpp places.h
    state.cpp state.h
    uses.cpp uses.h
    wayback.cpp wayback.h
)
ng_use_common_qml(kcm_ngscreens)
ng_use_screen_names(kcm_ngscreens)
# (a choice among pictures as on the page "Look"; the chips of the page "Screen lock")
qt_add_resources(kcm_ngscreens "nglook_kcm_ngscreens" PREFIX "/kcm/kcm_ngscreens" BASE "${CMAKE_SOURCE_DIR}/pages/look/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/look/ui/Choice.qml" "${CMAKE_SOURCE_DIR}/pages/look/ui/Tones.qml")
qt_add_resources(kcm_ngscreens "nglock_kcm_ngscreens" PREFIX "/kcm/kcm_ngscreens" BASE "${CMAKE_SOURCE_DIR}/pages/lock/ui"
    FILES "${CMAKE_SOURCE_DIR}/pages/lock/ui/Chips.qml")
# (the thick sliders of the home)
qt_add_resources(kcm_ngscreens "nghome_kcm_ngscreens" PREFIX "/kcm/kcm_ngscreens" BASE "${CMAKE_SOURCE_DIR}/home/ui"
    FILES "${CMAKE_SOURCE_DIR}/home/ui/ThickSlider.qml" "${CMAKE_SOURCE_DIR}/home/ui/HomeLook.qml" "${CMAKE_SOURCE_DIR}/home/ui/Glow.qml"
    "${CMAKE_SOURCE_DIR}/home/ui/FocusRing.qml")
target_compile_definitions(kcm_ngscreens PRIVATE NG_LIBEXECDIR="${KDE_INSTALL_FULL_LIBEXECDIR}")

ecm_qt_declare_logging_category(kcm_ngscreens
    HEADER
        kcm_screen_debug.h
    IDENTIFIER
        KSCREEN_KCM
    CATEGORY_NAME
        ng.settings.screens
     DESCRIPTION "kscreen kcm (kscreen)" 
)

kconfig_add_kcfg_files(kcm_ngscreens GENERATE_MOC globalscalesettings.kcfgc)
kconfig_add_kcfg_files(kcm_ngscreens GENERATE_MOC kwincompositing_setting.kcfgc)
target_link_libraries(kcm_ngscreens PRIVATE
    kscreen_common
    Qt::DBus
    KF6::ConfigGui
    KF6::CoreAddons
    KF6::I18n
    Qt::Quick
    KF6::KCMUtilsQuick
    KF6::Screen
)

# what puts the screens back if nobody answers, or if the page is no longer there
add_executable(ng-settings-screens-guard guard.cpp state.cpp state.h places.cpp places.h wayback.cpp wayback.h)
target_link_libraries(ng-settings-screens-guard PRIVATE Qt::Core Qt::DBus Qt::Gui KF6::Screen)
install(TARGETS ng-settings-screens-guard DESTINATION ${KDE_INSTALL_LIBEXECDIR})

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
