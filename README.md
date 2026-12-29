# Settings NG

KDE's System Settings, reorganised for the NG desktop: nine categories named for what you want to do, a home page with
the state of the computer at a glance, and a plainer sidebar.

It is a separate program (`ng-settings`), installed beside the system's System Settings without replacing it. The
pages themselves are KDE's own settings modules; Settings NG decides where each one goes and how it is reached.

## What is different

- **Nine categories**: Network & Connections, Display & Light, Sound, Appearance, Windows & Desktop, Devices,
  Apps & Files, Privacy & Security, System. The place of every page is in `app/ngcategories.h`; a page that is not
  listed there goes by its KDE category.
- **Home**: a search in your own words; the computer as it is now, drawn with its look, its light and its night light,
  with volume, brightness, Wi-Fi, Bluetooth, night light and do not disturb at hand (what the computer does not have is
  not shown); what is worth putting right, with the button that does it; the last settings changed, with their undo; the
  six pages you open most, or the ones you choose to keep there; and paths that go step by step. See `home/`.
- **Check-up**: what can be read about the computer (disk, battery, screen lock, firewall, night light…), each with a
  button that puts it right or opens its page, and a history of the settings that changed with an undo of each. The
  history is off until it is switched on there: a small systemd user service (`ng-settings-history`, see `history/`)
  then watches a fixed list of KDE's configuration files. See `pages/control/`.
- **Wi-Fi & networks**: one page for what you are connected to, the networks near you, the cable, VPNs and the hotspot.
  Fixed addresses, hidden and company networks, new VPNs stay on KDE's page, listed as "Advanced connections". See
  `pages/network/`; the parts that such pages share (cards, rows, colours) are in `pages/common/`.
- **Look**: light, dark or automatic, the accent colour, the installed themes as pictures, the wallpaper and what is in
  use for the rest (icons, pointer, typeface…), on one page. Before a theme is applied it says what changes; the panels
  stay unless one asks; and "Undo" puts back the settings exactly as they were, Breeze NG's included (it works on KDE's
  files as they are written, see `pages/look/lookundo.cpp`), and the wallpaper. What it cannot bring back, if one asks
  for the theme's panels, are the panels and what was on the desktop (nor the wallpapers of other activities): the page
  says so before. If how things are now cannot be saved, nothing is changed. KDE's page, to get and remove themes, is
  listed as "Get or remove themes". See `pages/look/`.
- **Bluetooth**: your devices with their battery, connected or not by one button; adding one, with the code to compare in
  the page itself; the name and the visibility of this computer. Received files, several adapters and the rest stay on
  KDE's page, listed as "Advanced Bluetooth". See `pages/bluetooth/`.
- **Mouse & touchpad**: a tab for each kind of pointing device that is there (touchpad, mouse, TrackPoint), with its
  speeds, the direction of scrolling as pictures, tap to click, the pauses of the touchpad, the left hand, and a place to
  try them. A pointer is not turned off when it is the only one; with only a mouse left (or something else that
  can be unplugged) it comes back on by itself after 15 seconds unless one says that the other one works, also if the page is closed or crashes (a small program,
  `ng-settings-pointer-guard`, waits for that). Acceleration, other buttons and click areas stay on KDE's two pages,
  listed as "Advanced mouse" and "Advanced touchpad". It needs Plasma on Wayland. See `pages/pointer/`.
- **Keyboard**: the languages the keyboard writes in, by names one recognises ("English (US), with accents"): a click uses
  one; to add one, a search by language, country or name; they are dragged, or moved with the arrows, into the order one
  wants. The keys of the one in use are drawn, from its true keymap, under a field to try them. Then how to go from one to
  the other, and how a key held down repeats; folded below, the key for special characters (it says beforehand what the
  right Alt would no longer write), what Caps Lock does, the number pad. What may keep one from writing has its "Undo"
  beside it, and the last language that writes the letters a password is made of is not removed without asking. It writes KDE's own
  settings, leaves alone the options it does not know, and opening it changes nothing; where one has chosen no language it
  shows the computer's own, which stays the first when another is added. If the login screen writes in another one, it says
  so. The model, a shortcut for each language and all the options stay on KDE's page, listed as "Advanced keyboard". See
  `pages/keyboard/` (`keyrules.cpp` has the rules, as KWin applies them).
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
- **Night light**: whether it is on and until when, how warm (a slider with the real colours, which the screen shows for a
  moment while one chooses), and when: at sunset, at hours of your own, or always, with tonight's hours and a drawing of
  the day. It writes the settings of KDE's pages, tells KWin and the hours' service as they do, and leaves alone what it
  does not offer. The colour by day, the place on the map and how long the change takes stay on KDE's pages, listed as
  "Advanced night light" and "Day and night hours". It needs Plasma on Wayland. See `pages/night/`.
- **Notifications**: whether they show up or there is silence, and until when; when they are silent by themselves (full
  screen, sharing the screen, two screens with the same picture); one switch for each app, first the ones that have sent
  some, with the rest a click away; where they show up, on a drawing of the screen, and for how long, with one to try. It
  writes Plasma's own settings, one key at a time, so the panel follows at once, and opening it changes nothing. A silence
  that a program asked for is told, and ended with the panel's own action. The kinds of events, the sounds, the
  unimportant ones and the key stay on KDE's page, listed as "Advanced notifications". See `pages/notifications/`.
- **Default apps**: a card for each use (browser, mail, pictures, music, video, PDF, text, folders, terminal) with the app
  in use; a click unfolds the ones that can do it, with what each one does not open, and “Undo”. Below, any other kind of
  file: one types its extension or drops a file, and sees or changes what opens it, for that kind alone. It writes the
  user's `mimeapps.list` as KDE's page does, line by line, so that the rest of the file stays as it is; opening it changes
  nothing. Phone numbers, maps, calendars and archives stay on KDE's page, listed as "Advanced apps". See
  `pages/apps/`.
- **Accessibility**: by what is hard (seeing, hearing, typing, pointing, things that move), with what is on at the top and
  a button to turn each off. The enlarged screen, the magnifying glass, the inverted and the corrected colours and the
  screen reader are on trial for 15 seconds: without a “Yes, keep it” they go back by themselves, also if the program is closed
  or crashes meanwhile (`ng-settings-access-guard`). The correction of the colours is chosen by looking at four samples.
  Text size, pointer, light and contrast are links to the pages that set them; the rest stays on KDE's page, listed as
  "Advanced accessibility". See `pages/access/`.
- **Start & session**: what starts by itself, one switch for each, first what the user has added and then, folded, the parts
  of the system in plain words, with what is lost without the ones the desktop needs. Programs are added from the installed
  ones or as a command, which is looked at and never run; each can wait some seconds, and what is taken off comes back with
  "Undo" as the very same file. Below, what opens again at login (as it was, a fixed set, nothing) with what Plasma on
  Wayland truly brings back, the programs never to open again, and the question before leaving. A file is changed line by
  line, a part of the system is only turned off by a file of the user's own (marked `X-NG-Off`, and gone when it is turned
  on again), and nothing is started or closed from there.
  Scripts at other moments and the firmware stay on KDE's pages, listed as "Advanced autostart" and "Advanced session".
  See `pages/session/` (`entries.cpp` has the rules, as systemd applies them).
- **Screens**: drawn to scale and called by a plain name ("Dell 27-inch"), dragged where they stand on the desk or moved with
  Shift and the arrows; side by side, all the same, or only one, chosen by its picture; for the chosen screen the brightness,
  the size of texts and windows, the resolution, which way up it stands, how smooth it is and HDR; colour profiles, games,
  television settings and the rest are folded below. Every change acts at once and can be undone while the page is
  open, until a screen is plugged in or unplugged or something else changes them. One that could leave you without a picture asks
  "Can you see well like this?" and goes back by itself after 15 seconds, also if a screen is unplugged meanwhile, or if the
  program is closed or stops working: a small program of its own (`ng-settings-screens-guard`) sees to it. See `pages/screens/`.
- **Devices & volumes**: where the sound goes, what hears you, how loud each app is, and the system sounds: whether there
  are any, which ones, and a button to hear them. Plugs, profiles, left and right and a test are folded under each device; an
  app can be moved to another one from its line. The names of the devices stay on KDE's page, listed as "Advanced audio"; new
  sounds are installed from "System sound themes". See `pages/sound/`.
- **Date & time**: the clock, the city whose hour it shows and when the clocks go forward or back; whether the time is set by
  itself, and if not the date and the hour typed by hand, with how far the clock goes said before it is done (a step of more
  than a day is asked about; around midnight an hour alone is the nearest one, of yesterday or tomorrow); the city,
  found by city, country, region or "UTC+5:30" in one's own language, with the hour there beside each and an "Undo".
  Every change goes through systemd's service (`org.freedesktop.timedate1`), which asks for the password; if that is not
  given nothing changes and what was typed stays. The way dates are written and the other cities of the panel's clock
  are only shown, with where they are changed: programs follow the region, and Plasma keeps the panel's settings in
  memory. The map of the time zones stays on KDE's page, listed as "Advanced clock". See `pages/clock/`.
- **Using windows**: one click or two to open things, with a folder to try it on; what a window does when it is brought to
  an edge or double clicked on its title, where new ones open, and how one chooses the one to type in; the desktops as
  small screens, to add, name and remove (KWin says where the windows go; one that comes back with "Undo" is a new one for
  it, so tiles arranged by hand on it and window rules that name it are not kept); a drawing of the screen to choose what
  each corner and edge does; the lists of Alt+Tab as pictures, with KDE's own sample to try them, and whether minimised
  windows and those of the other desktops are in them; the speed of the animations, windows that wobble, darker ones
  behind, the blur behind the glass. The blur is one switch whatever does it: KDE's effect or one made from it (Better
  Blur DX, Better Blur, Glass, any other with "blur" in its name). It is on when any of them is; it turns off the one at
  work and brings back the one that was on last, and never leaves two of them on. Everything acts at once and has its
  undo, one key at a time; a desktop is asked of KWin, never written in its file. Their order is changed by dragging them
  in KWin's own view, whose keys are shown: there is no way to do it from outside. The rest stays on KDE's pages, linked
  at the foot: "Advanced windows", "Advanced desktops", "Advanced corners", "Advanced Alt+Tab", "All the effects", the
  rules, the scripts, the activities, the shortcuts and "Clicks and scrolling". See `pages/windows/`.
- **Sidebar**: each category is a row with a coloured icon; only the open one shows its pages.
- **Shorter names** for some pages (Screens, Devices & volumes, Language & region…).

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
