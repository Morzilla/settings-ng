# Settings NG

KDE's System Settings, reorganised for the NG desktop: nine categories named for what you want to do, a home page with
the state of the computer at a glance, and a plainer sidebar.

It is a separate program (`ng-settings`), installed beside the system's System Settings without replacing it. The
pages themselves are KDE's own settings modules; Settings NG decides where each one goes and how it is reached.

## What is different

- **Nine categories**: Network & Connections, Display & Light, Sound, Appearance, Windows & Desktop, Devices,
  Apps & Files, Privacy & Security, System. The place of every page is in `app/ngcategories.h`; a page that is not
  listed there goes by its KDE category.
- **Home**: a search over every page; Wi-Fi, Bluetooth, battery and sound as tiles that also open their pages; the
  pages you use most; a few things worth a look (night light off, Bluetooth off, a worn battery). See `home/`.
- **Sidebar**: each category is a row with a coloured icon; only the open one shows its pages.
- **Shorter names** for some pages (Screens, Devices & volumes, Power & battery…).

## Building

Settings NG is built against the installed Plasma, like System Settings (it starts from System Settings 6.8.4):

```
cmake -B build -DCMAKE_INSTALL_PREFIX=/opt/ng/settings-ng
cmake --build build
sudo cmake --install build
```

To run it from that prefix, its categories and its home page must be found:

```
XDG_DATA_DIRS=/opt/ng/settings-ng/share:$XDG_DATA_DIRS \
QT_PLUGIN_PATH=/opt/ng/settings-ng/lib64/plugins:$QT_PLUGIN_PATH \
/opt/ng/settings-ng/bin/ng-settings
```

## License

Like System Settings, GPL-2.0-or-later (see `LICENSES/`).
