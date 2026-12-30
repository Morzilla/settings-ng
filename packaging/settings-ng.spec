# SPDX-License-Identifier: CC0-1.0
%global commit      7131b84c504cd46436466e4761798e87b8410862
%global shortcommit %(c=%{commit}; echo ${c:0:7})
%global snapdate    202612301816
# snapdate: date and time of the commit (YYYYMMDDHHMM), so that two snapshots of one day sort in order

# Settings NG is a program of its own (ng-settings), beside the system's System Settings, which it leaves as it is.
# Its own pages (the home, Look, Wi-Fi & networks, Bluetooth, Keyboard, Mouse & touchpad, Power & battery, Night light, Screen lock, Notifications, Default apps, Accessibility, Date & time, Devices & volumes, Screens, Check-up) are in a plugin folder of its own, which the program adds to
# its plugin path: the system's System Settings does not list them.
%global ngplugins   %{_libdir}/ng-settings/plugins

Name:           settings-ng
Version:        6.8.4^%{snapdate}git%{shortcommit}
Release:        1%{?dist}
Summary:        KDE's System Settings reorganised for the NG desktop
License:        GPL-2.0-or-later AND LGPL-2.0-only AND GPL-2.0-only
URL:            https://github.com/Morzilla/settings-ng
Source0:        %{url}/archive/%{commit}/settings-ng-%{shortcommit}.tar.gz

BuildRequires:  cmake >= 3.16
BuildRequires:  gcc-c++
BuildRequires:  extra-cmake-modules
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtbase-private-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  cmake(KF6Auth)
BuildRequires:  cmake(KF6Crash)
BuildRequires:  cmake(KF6ItemViews)
BuildRequires:  cmake(KF6ItemModels)
BuildRequires:  cmake(KF6KCMUtils)
BuildRequires:  cmake(KF6I18n)
BuildRequires:  cmake(KF6KIO)
BuildRequires:  cmake(KF6Service)
BuildRequires:  cmake(KF6IconThemes)
BuildRequires:  cmake(KF6WidgetsAddons)
BuildRequires:  cmake(KF6WindowSystem)
BuildRequires:  cmake(KF6XmlGui)
BuildRequires:  cmake(KF6DBusAddons)
BuildRequires:  cmake(KF6Config)
BuildRequires:  cmake(KF6GuiAddons)
BuildRequires:  cmake(KF6Kirigami)
BuildRequires:  cmake(KF6KirigamiPlatform)
BuildRequires:  cmake(KF6JobWidgets)
BuildRequires:  cmake(KF6Runner)
BuildRequires:  cmake(KF6ColorScheme)
BuildRequires:  cmake(KF6CoreAddons)
BuildRequires:  cmake(KF6NetworkManagerQt)
BuildRequires:  cmake(KNightTime)
BuildRequires:  cmake(PlasmaActivities)
BuildRequires:  cmake(PlasmaActivitiesStats)
BuildRequires:  cmake(KF6Screen)
BuildRequires:  cmake(PlasmaQuick)
BuildRequires:  pkgconfig(xkbcommon) >= 1.10
BuildRequires:  pkgconfig(xkbregistry)
BuildRequires:  pkgconfig(libcanberra)
BuildRequires:  pkgconfig(icu-i18n)
BuildRequires:  systemd-rpm-macros
# (what its pages use at run time: Plasma's audio and network modules, Bluetooth, the power data, the screens)
Requires:       plasma-pa
# (the system sounds that the page for the sound chooses and plays)
Recommends:     ocean-sound-theme
Requires:       plasma-nm
# (the code to share a Wi-Fi network)
Requires:       kf6-prison
Requires:       kf6-bluez-qt
# (plasma-apply-lookandfeel and plasma-apply-colorscheme, which apply the themes and the colours)
# (and KDE's pages for the night light, the hours of day and night and the notifications, one click away from ours, and
# the panel that shows the notifications)
Requires:       plasma-workspace
# (its session: what starts by itself, what opens again and the question before leaving, with KDE's page for the first)
# (the service that says when day and night come)
Requires:       knighttime
# (KDE's own Bluetooth page and its steps to pair, one click away from ours)
Requires:       bluedevil
# (KDE's pages for the keyboard, the mouse, the touchpad, the clock and the session, one click away from ours)
Requires:       plasma-desktop
# (what enlarges the screen, inverts and corrects the colours, and takes the keys one at a time; the desktops, the corners
# and Alt+Tab, with its sample and KDE's pages for them)
Requires:       kwin
# (the screen reader and a voice for it: the page "Accessibility" says so when they are missing)
Recommends:     orca
Recommends:     speech-dispatcher-espeak-ng
# (the layouts of the keyboard, with their names; the names of languages and countries)
Requires:       xkeyboard-config
Requires:       iso-codes
# (the service that keeps the clock and asks for the password, and the time zones; what sets the clock from the network:
# the page "Date & time" says so when it is missing)
Requires:       systemd
Requires:       tzdata
Recommends:     chrony
# (the program that reads the list of the default apps again, which the page "Default apps" runs)
Requires:       kf6-kservice
# (KDE's page for the kinds of file, one click away from it)
Requires:       kde-cli-tools
# (the battery, the modes and the times: UPower and KDE's power service, whose page is one click away from ours)
Requires:       powerdevil
# (the screen lock, and KDE's page for its picture and its keys)
Requires:       kscreenlocker
Requires:       upower
Requires:       plasma5support
Requires:       kscreen
Requires:       kf6-kcmutils
Enhances:       breeze-ng

%description
KDE's System Settings, reorganised for the NG desktop: a program of its own,
"Settings NG", installed beside System Settings without replacing it.

- Nine categories named for what one wants to do: Network & Connections,
  Display & Light, Sound, Appearance, Windows & Desktop, Devices, Apps & Files,
  Privacy & Security, System; Info Center's pages under System, About this
  system.
- A home page: a search in one's own words; the computer at a glance, with its
  look, volume, brightness, Wi-Fi, Bluetooth, night light and do not disturb;
  what is worth putting right; the last changes, with their undo; the pages
  used most, or the chosen ones.
- A page for the look: light or dark, the colour, the themes and the wallpaper,
  with an undo that puts the settings back as they were (not the panels, if one
  has asked for the theme's: the page says so before).
- New pages for sound (Devices & volumes), screens, the night light, the screen
  lock, the notifications, Bluetooth, the keyboard, mouse and touchpad, power
  and battery, the default apps, accessibility, date and time, windows and
  desktops (with the corners and Alt+Tab), and what starts by itself or opens
  again at login.
- Check-up: how the computer is doing, and a history of the settings that
  changed, each with an undo. The history is off until it is switched on there.
- A plainer sidebar, shorter names, and a way back to the page shown before.

%prep
%autosetup -n settings-ng-%{commit}

%build
%cmake -DCMAKE_BUILD_TYPE=Release -DKDE_INSTALL_PLUGINDIR=%{ngplugins} -DBUILD_TESTING=OFF \
    -DKDE_INSTALL_LIBEXECDIR=%{_libexecdir} -DKDE_INSTALL_SYSTEMDUSERUNITDIR=%{_userunitdir}
%cmake_build

%install
%cmake_install
test -x %{buildroot}%{_bindir}/ng-settings
test -f %{buildroot}%{ngplugins}/plasma/kcms/systemsettings/kcm_ngsettingshome.so
# (the unit names the program by its path, written at install time)
grep -qF 'ExecStart="%{_libexecdir}/ng-settings-history"' %{buildroot}%{_userunitdir}/ng-settings-history.service
test -x %{buildroot}%{_libexecdir}/ng-settings-pointer-guard
test -x %{buildroot}%{_libexecdir}/ng-settings-access-guard
test -x %{buildroot}%{_libexecdir}/ng-settings-screens-guard
# (the launchers KDE's build makes for each page would open them in the system's System Settings)
rm -f %{buildroot}%{_datadir}/applications/kcm_ng*.desktop

# The history's service is the user's to switch on, from the page: no preset, no %%systemd_user_post, which could enable
# it. At the removal of the package its link is taken away, and after an update it is restarted where it runs.
%preun
%systemd_user_preun ng-settings-history.service

%postun
%systemd_user_postun_with_restart ng-settings-history.service

%files
%license LICENSES/*
%doc README.md
%{_bindir}/ng-settings
%{_datadir}/applications/org.ng.settings.desktop
%{_datadir}/ng-settings
%dir %{_libdir}/ng-settings
%{ngplugins}
%{_libexecdir}/ng-settings-history
%{_libexecdir}/ng-settings-pointer-guard
%{_libexecdir}/ng-settings-access-guard
%{_libexecdir}/ng-settings-screens-guard
%{_userunitdir}/ng-settings-history.service

%changelog
* Wed Dec 30 2026 Morzilla <3956663+Morzilla@users.noreply.github.com> - 6.8.4^202612301816git7131b84-1
- The line under a page's title is level with the one under the sidebar's search, with Breeze NG's panels in relief too

* Tue Dec 29 2026 Morzilla <3956663+Morzilla@users.noreply.github.com> - 6.8.4^202612291808gitc8ee51e-1
- New pages: Screens, drawn to scale with a way back, and Using windows, with desktops, corners and Alt+Tab
- Sound: plugs, profiles, balance and a test under each device
- Pages open sooner, and a click is answered at once
- Desktop computers: no page speaks of a battery, touchpad or Wi-Fi that is not there
- Keyboard: no crash where no layout is set anywhere

* Tue Dec 22 2026 Morzilla <3956663+Morzilla@users.noreply.github.com> - 6.8.4^202612220015git7eb3c96-1
- First package
