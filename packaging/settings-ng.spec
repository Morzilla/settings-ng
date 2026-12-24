# SPDX-License-Identifier: CC0-1.0
%global commit      3b834ff0cc00255e8d40b65aed0d86e504e2f80c
%global shortcommit %(c=%{commit}; echo ${c:0:7})
%global snapdate    202612241222
# snapdate: date and time of the commit (YYYYMMDDHHMM), so that two snapshots of one day sort in order

# Settings NG is a program of its own (ng-settings), beside the system's System Settings, which it leaves as it is.
# Its own pages (the home, the look, the network, the sound and so on) are in a plugin folder of its own, which the
# program adds to its plugin path: the system's System Settings does not list them.
%global ngplugins   %{_libdir}/ng-settings/plugins

# The program uses private parts of Qt (a header of its windows', to open where it was left, and what registers its QML
# types), so the package requires the Qt minor version it was built with. When a Fedora moves to a new one, the same
# sources are built again with the macro qtbuilt set to ".qt6.13" before this spec. It must be a fixed text: a value
# read from the build root changes the source package's name between mock's two passes and the build fails.

Name:           settings-ng
Version:        6.8.4^%{snapdate}git%{shortcommit}
Release:        1%{?qtbuilt}%{?dist}
Summary:        KDE's System Settings reorganised for the NG desktop
License:        GPL-2.0-or-later AND LGPL-2.0-only AND (GPL-2.0-only OR GPL-3.0-only)
URL:            https://github.com/Morzilla/settings-ng
Source0:        %{url}/archive/%{commit}/settings-ng-%{shortcommit}.tar.gz

BuildRequires:  cmake >= 3.16
BuildRequires:  gcc-c++
BuildRequires:  extra-cmake-modules >= 6.30
BuildRequires:  qt6-qtbase-devel >= 6.11
BuildRequires:  qt6-qtbase-private-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  cmake(KF6Auth) >= 6.30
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
BuildRequires:  cmake(KNightTime) >= 6.8
BuildRequires:  cmake(PlasmaActivities) >= 6.8
BuildRequires:  cmake(PlasmaActivitiesStats) >= 6.8
BuildRequires:  cmake(KF6Screen) >= 6.8
BuildRequires:  cmake(PlasmaQuick)
BuildRequires:  pkgconfig(xkbcommon) >= 1.10
BuildRequires:  pkgconfig(xkbregistry)
BuildRequires:  pkgconfig(libcanberra)
BuildRequires:  pkgconfig(icu-i18n)
BuildRequires:  desktop-file-utils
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
Requires:       plasma-workspace >= 6.8
# (its session: what starts by itself, what opens again and the question before leaving, with KDE's page for the first)
# (the service that says when day and night come)
Requires:       knighttime
# (KDE's own Bluetooth page and its steps to pair, one click away from ours)
Requires:       bluedevil
# (KDE's pages for the keyboard, the mouse, the touchpad, the clock and the session, one click away from ours)
Requires:       plasma-desktop
# (what enlarges the screen, inverts and corrects the colours, and takes the keys one at a time)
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
Requires:       kscreen
# (and the command that sets the screens)
Requires:       libkscreen
# (the pages' controls and lists)
Requires:       kf6-kcmutils >= 6.30
Requires:       kf6-kirigami >= 6.30
Requires:       kf6-qqc2-desktop-style
Requires:       kf6-kitemmodels
# (System Settings, which stays the desktop's own: its catalogue has the translations of the texts the two share.
# Info Center's pages are under "About this system"; Discover and Filelight answer to what the home page and Check-up
# find: without them it does not offer them)
Recommends:     plasma-systemsettings
Recommends:     kinfocenter
Recommends:     plasma-discover
Recommends:     filelight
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
  and battery, the default apps, accessibility, date and time, and what starts
  by itself or opens again at login.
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
# (the launchers KDE's build makes for each page would open them in the system's System Settings)
rm -f %{buildroot}%{_datadir}/applications/kcm_ng*.desktop

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/org.ng.settings.desktop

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
%{_userunitdir}/ng-settings-history.service

%changelog
* Thu Dec 24 2026 Morzilla <3956663+Morzilla@users.noreply.github.com> - 6.8.4^202612241222git3b834ff-1
- First package
