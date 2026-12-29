
add_executable(systemsettings)
ecm_add_qml_module(systemsettings URI org.kde.systemsettings GENERATE_PLUGIN_SOURCE)

ki18n_wrap_ui(systemsettings externalModule.ui)

target_sources(systemsettings PRIVATE
    main.cpp
    SettingsBase.cpp
    SettingsBase.h
    SidebarMode.cpp
    SidebarMode.h
    ExternalAppModule.cpp
    ExternalAppModule.h
    kcmmetadatahelpers.h
    MenuItem.cpp
    MenuItem.h
    computerparts.cpp
    computerparts.h
    ngcategories.h
    pageturn.cpp
    pageturn.h
    standin.cpp
    standin.h
    windowplace.cpp
    windowplace.h
    MenuModel.cpp
    MenuModel.h
    MenuProxyModel.cpp
    MenuProxyModel.h
    ModuleView.cpp
    ModuleView.h
)

ecm_target_qml_sources(systemsettings SOURCES
    qml/CategoriesPage.qml
    qml/CategoryItem.qml
    qml/HamburgerMenuButton.qml
    qml/IntroPage.qml
    qml/Main.qml
    qml/SideBarItem.qml
    qml/SubCategoryPage.qml
    RESOURCES
    images/plasma-logo.svg
)

target_compile_definitions(systemsettings PRIVATE -DPROJECT_VERSION="${PROJECT_VERSION}" -DNG_PLUGIN_DIR="${KDE_INSTALL_FULL_PLUGINDIR}")

target_link_libraries(systemsettings PRIVATE
    systemsettings_debug
    KF6::Crash
    KF6::ItemViews
    KF6::ItemModels
    KF6::KCMUtils
    KF6::I18n
    KF6::IconThemes
    KF6::KIOWidgets
    KF6::Service
    KF6::WindowSystem
    KF6::XmlGui
    KF6::DBusAddons
    KF6::ConfigGui
    KF6::GuiAddons # UrlHanlder handles help:/ urls
    KF6::AuthCore
    KF6::I18nQml
    KF6::ColorScheme
    Plasma::Activities
    Qt::DBus
    Qt::QuickWidgets
    Qt::Qml
    Qt::Quick
)

# the window's place, kept by the compositor: Qt has it only in its private headers
find_package(Qt6GuiPrivate ${QT_MIN_VERSION} QUIET)
target_compile_definitions(systemsettings PRIVATE WITH_WINDOW_SESSION=$<BOOL:${Qt6GuiPrivate_FOUND}>)
if(Qt6GuiPrivate_FOUND)
    target_link_libraries(systemsettings PRIVATE Qt6::GuiPrivate)
endif()

kconfig_target_kcfg_file(systemsettings FILE systemsettings-config.kcfg CLASS_NAME Settings MUTATORS)

# Settings NG: the program is ng-settings, beside the system's System Settings
set_target_properties(systemsettings PROPERTIES OUTPUT_NAME ng-settings)
install(TARGETS systemsettings ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(PROGRAMS org.ng.settings.desktop DESTINATION ${KDE_INSTALL_APPDIR})

ecm_finalize_qml_module(systemsettings)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()
