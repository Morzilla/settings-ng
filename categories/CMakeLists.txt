# Settings NG: our nine categories (see app/ngcategories.h for the place of each page)
install(FILES
    settings-root-category.desktop
    ng-network.desktop
    ng-display.desktop
    ng-sound.desktop
    ng-appearance.desktop
    ng-windows.desktop
    ng-devices.desktop
    ng-apps.desktop
    ng-privacy.desktop
    ng-system.desktop
    ng-info.desktop
    DESTINATION ${KDE_INSTALL_DATADIR}/ng-settings/categories
)
