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
- **Check-up**: what can be read about the computer (disk, battery, screen lock, firewall, night light…), each with a
  button that puts it right or opens its page, and a history of the settings that changed with an undo of each. The
  history is off until it is switched on there: a small systemd user service (`ng-settings-history`, see `history/`)
  then watches a fixed list of KDE's configuration files. See `pages/control/`.
- **Wi-Fi & networks**: one page for what you are connected to, the networks near you, the cable, VPNs and the hotspot.
  Fixed addresses, hidden and company networks, new VPNs stay on KDE's page, listed as "Advanced connections". See
  `pages/network/`; the parts that such pages share (cards, rows, colours) are in `pages/common/`.
- **Look**: light, dark or automatic, the accent colour, the installed themes as pictures, the wallpaper and what is in
  use for the rest (icons, pointer, typeface…), on one page. Before a theme is applied it says what changes; the panels
  stay unless one asks; and "Undo" puts back exactly what was there, Breeze NG's settings included (it works on KDE's
  files as they are written, see `pages/look/lookundo.cpp`). KDE's page, to get and remove themes, is listed as "Get
  or remove themes". See `pages/look/`.
- **Bluetooth**: your devices with their battery, connected or not by one button; adding one, with the code to compare in
  the page itself; the name and the visibility of this computer. Received files, several adapters and the rest stay on
  KDE's page, listed as "Advanced Bluetooth". See `pages/bluetooth/`.
- **Mouse & touchpad**: a tab for each kind of pointing device that is there (touchpad, mouse, TrackPoint), with its
  speeds, the direction of scrolling as pictures, tap to click, the pauses of the touchpad, the left hand, and a place to
  try them. A pointer is not turned off when it is the only one; with only a mouse left (or something else that
  can be unplugged) it comes back on by itself after 15 seconds unless one says that the other one works, also if the page is closed or crashes (a small program,
  `ng-settings-pointer-guard`, waits for that). Acceleration, other buttons and click areas stay on KDE's two pages,
  listed as "Advanced mouse" and "Advanced touchpad". It needs Plasma on Wayland. See `pages/pointer/`.
- **Power & battery**: how full the battery is, what it is doing and how worn it is; the mode; when the screen goes off,
  when the computer sleeps and what the lid does, on battery and plugged in; the charge limit, where the computer has
  one; what keeps the computer awake. It writes KDE's own settings, a few keys at a time, and opening it changes
  nothing. Dimming, the low battery, the power button and scripts stay on KDE's page, listed as "Advanced power". See
  `pages/power/` (`powersettings.cpp` is also what the home's path for the battery reads and writes with).
- **Screen lock**: what happens to who leaves the computer (the screen goes off, it locks, it wants the password), in
  words and as steps; when it locks by itself, how soon it wants the password, the lock at sleep, the keys, "Lock now".
  If the computer goes into the session by itself when it is turned on, it offers to lock it right then. It writes KDE's
  own settings, one at a time, and opening it changes nothing. The picture, the clock and the keys stay on KDE's page,
  listed as "Lock: look and keys". See `pages/lock/` (`locksettings.cpp` has the rules, as KDE's lock applies them).
- **Sidebar**: each category is a row with a coloured icon; only the open one shows its pages.
- **Shorter names** for some pages (Screens, Devices & volumes, Default apps…).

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
