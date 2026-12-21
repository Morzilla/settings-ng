add_definitions(-DTRANSLATION_DOMAIN=\"kcm_kscreen\")

# Settings NG: KDE's screens page (kscreen 6.8.4, kcm/ and common/), its look redrawn as in the mock-up of 2026-12-21.
# Its texts stay in KDE's catalogue, kcm_kscreen.
find_package(KF6Screen REQUIRED)
find_package(PlasmaQuick REQUIRED)
add_subdirectory(common)
kcmutils_add_qml_kcm(kcm_ngscreens)

target_sources(kcm_ngscreens PRIVATE
    config_handler.cpp config_handler.h
    kcm.cpp kcm.h
    output_model.cpp output_model.h
)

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
    Plasma::PlasmaQuick
    KF6::KCMUtilsQuick
    KF6::Screen
)
