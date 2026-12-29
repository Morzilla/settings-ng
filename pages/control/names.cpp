/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "names.h"
#include "policy.h"

#include <KConfig>
#include <KConfigGroup>
#include <KDesktopFile>
#include <KPluginMetaData>

#include <QColor>
#include <QFile>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTime>

#include <libintl.h>

using namespace Qt::StringLiterals;
using namespace NgHistory;

namespace
{
bool italian()
{
    return QLocale().language() == QLocale::Italian;
}

QString t(const char *en, const char *it)
{
    return QString::fromUtf8(italian() ? it : en);
}

enum Format {
    Plain,
    Switch,
    Minutes,
    Seconds,
    Milliseconds,
    Theme,
    Font,
    Colour,
    Kelvin,
    Points,
    App,
    Percent,
    PercentOf255,
    OutOfTen,
    PerSecond,
    Speed, // of the animations
    TimeOfDay,
    Icons,
    Cursors,
    Colours,
    PanelStyle,
    WidgetStyle,
    Sounds,
    TabLook,
    Region,
    Languages,
    Layouts,
    TitleButtons,
    Words, // a value with a word of its own, from the table below
    Unsaid, // a value that means nothing to a person: only that it changed is said
};

struct Name {
    const char *file;
    const char *group; // the groups in it after "/"; "*" for any
    const char *key; // "*" for any
    const char *en;
    const char *it;
    const char *page;
    Format format = Plain;
    const char *standard = nullptr; // what holds when the key is not there, if it is the same everywhere
};

// (in order of weight: an entry with more than one takes the name of the first)
constexpr Name table[] = {
    {"kdeglobals", "KDE", "LookAndFeelPackage", "Theme", "Tema", "kcm_nglook", Theme},
    {"kdeglobals", "KDE", "AutomaticLookAndFeel", "Theme that follows day and night", "Tema che segue giorno e notte", "kcm_nglook", Switch, "false"},
    {"kdeglobals", "KDE", "DefaultLightLookAndFeel", "Theme for the day", "Tema per il giorno", "kcm_nglook", Theme},
    {"kdeglobals", "KDE", "DefaultDarkLookAndFeel", "Theme for the night", "Tema per la notte", "kcm_nglook", Theme},
    {"kwinrc", "NightColor", "Active", "Night light", "Luce notturna", "kcm_ngnight", Switch, "false"},
    {"kwinrc", "NightColor", "Mode", "When the night light is on", "Quando è accesa la luce notturna", "kcm_ngnight", Words, "DarkLight"},
    {"kwinrc", "NightColor", "NightTemperature", "Warmth of the night light", "Calore della luce notturna", "kcm_ngnight", Kelvin, "4500"},
    {"kwinrc", "NightColor", "DayTemperature", "Colour of the screen by day", "Colore dello schermo di giorno", "kcm_nightlight", Kelvin, "6500"},
    {"knighttimerc", "Times", "SunsetStart", "Evening begins at", "La sera comincia alle", "kcm_ngnight", TimeOfDay, "18:00:00"},
    {"knighttimerc", "Times", "SunriseStart", "Morning begins at", "La mattina comincia alle", "kcm_ngnight", TimeOfDay, "06:00:00"},
    {"knighttimerc", "General", "Source", "What day and night go by", "Su cosa si regolano giorno e notte", "kcm_ngnight", Words, "Location"},
    {"kscreenlockerrc", "Daemon", "Autolock", "Screen lock when you are away", "Blocco dello schermo quando ti allontani", "kcm_nglock", Switch, "true"},
    {"kscreenlockerrc", "Daemon", "Timeout", "The screen locks after", "Lo schermo si blocca dopo", "kcm_nglock", Minutes, "5"},
    {"kscreenlockerrc", "Daemon", "LockGrace", "Time to come back without a password", "Tempo per tornare senza password", "kcm_nglock", Seconds, "5"},
    {"kscreenlockerrc", "Daemon", "LockOnResume", "Lock after sleep", "Blocco dopo la sospensione", "kcm_nglock", Switch, "true"},
    {"kscreenlockerrc", "Daemon", "RequirePassword", "Password to unlock", "Password per sbloccare", "kcm_nglock", Switch, "true"},
    {"kscreenlockerrc", "Daemon", "LockOnStart", "Lock as soon as the computer is turned on", "Blocco appena si accende il computer", "kcm_nglock", Switch, "false"},
    {"kdeglobals", "General", "font", "Typeface", "Carattere", "kcm_fonts", Font},
    {"kdeglobals", "General", "menuFont", "Typeface of the menus", "Carattere dei menu", "kcm_fonts", Font},
    {"kdeglobals", "General", "toolBarFont", "Typeface of the toolbars", "Carattere delle barre", "kcm_fonts", Font},
    {"kdeglobals", "General", "smallestReadableFont", "Typeface of small text", "Carattere del testo piccolo", "kcm_fonts", Font},
    {"kdeglobals", "General", "fixed", "Typeface of code", "Carattere a larghezza fissa", "kcm_fonts", Font},
    {"kdeglobals", "WM", "activeFont", "Typeface of window titles", "Carattere dei titoli", "kcm_fonts", Font},
    {"kdeglobals", "General", "XftHintStyle", "Sharpness of the letters", "Nitidezza delle lettere", "kcm_fonts", Words},
    {"kdeglobals", "General", "ColorScheme", "Colours", "Colori", "kcm_colors", Colours},
    {"kdeglobals", "General", "AccentColor", "Accent colour", "Colore principale", "kcm_nglook", Colour},
    {"kdeglobals", "General", "accentColorFromWallpaper", "Accent colour from the wallpaper", "Colore principale preso dallo sfondo", "kcm_nglook", Switch, "false"},
    {"kdeglobals", "Icons", "Theme", "Icons", "Icone", "kcm_icons", Icons},
    {"kdeglobals", "KDE", "widgetStyle", "Style of buttons and fields", "Stile di pulsanti e campi", "kcm_style", WidgetStyle},
    {"kdeglobals", "KDE", "SingleClick", "Open with a single click", "Aprire con un clic solo", "kcm_ngwindows", Switch, "false"},
    {"kdeglobals", "KDE", "AnimationDurationFactor", "Length of the animations", "Durata delle animazioni", "kcm_ngwindows", Speed, "1"},
    {"kdeglobals", "KDE", "contrast", "Contrast of the colours", "Contrasto dei colori", "kcm_colors", OutOfTen},
    {"kdeglobals", "General", "BrowserApplication", "Browser", "Browser", "kcm_ngapps", App},
    {"kdeglobals", "General", "TerminalApplication", "Terminal", "Terminale", "kcm_ngapps", App},
    {"kdeglobals", "General", "TerminalService", "Terminal", "Terminale", "kcm_ngapps", App},
    {"kdeglobals", "Sounds", "Enable", "System sounds", "Suoni del sistema", "kcm_ngsound", Switch, "true"},
    {"kdeglobals", "Sounds", "Theme", "System sounds", "Suoni del sistema", "kcm_ngsound", Sounds},
    {"kdeglobals", "WM", "*", "Colours", "Colori", "kcm_colors"},
    {"kcminputrc", "Mouse", "cursorTheme", "Pointer", "Puntatore", "kcm_cursortheme", Cursors},
    {"kcminputrc", "Mouse", "cursorSize", "Size of the pointer", "Dimensione del puntatore", "kcm_cursortheme", Points, "24"},
    {"kcminputrc", "Keyboard", "KeyRepeat", "A key held down", "Un tasto tenuto premuto", "kcm_ngkeyboard", Words, "repeat"},
    {"kcminputrc", "Keyboard", "RepeatDelay", "Wait before a key repeats", "Attesa prima che un tasto si ripeta", "kcm_ngkeyboard", Milliseconds, "600"},
    {"kcminputrc", "Keyboard", "RepeatRate", "Speed of a repeating key", "Velocità di ripetizione dei tasti", "kcm_ngkeyboard", PerSecond, "25"},
    {"kcminputrc", "Keyboard", "NumLock", "Num Lock at the start", "Bloc Num all'avvio", "kcm_ngkeyboard", Words, "2"},
    {"kxkbrc", "Layout", "LayoutList", "Keyboard layouts", "Lingue della tastiera", "kcm_ngkeyboard", Layouts},
    {"kxkbrc", "Layout", "Options", "Special keys of the keyboard", "Tasti speciali della tastiera", "kcm_ngkeyboard", Unsaid},
    {"kxkbrc", "Layout", "SwitchMode", "Where a language of the keyboard holds", "Dove vale la lingua della tastiera", "kcm_ngkeyboard", Words, "Global"},
    {"kxkbrc", "Layout", "*", "Keyboard layouts", "Lingue della tastiera", "kcm_ngkeyboard"},
    {"plasmarc", "Theme", "name", "Style of the panel", "Stile del pannello", "kcm_desktoptheme", PanelStyle},
    {"kwinrc", "Compositing", "AllowTearing", "Fastest answer in full screen", "Risposta più pronta a schermo intero", "kcm_ngscreens", Switch, "true"},
    {"kdeglobals", "KScreen", "XwaylandClientsScale", "Older programs (X11) grow by themselves", "I programmi più vecchi (X11) si ingrandiscono da soli", "kcm_ngscreens", Switch, "true"},
    {"kwinrc", "org.kde.kdecoration2", "theme", "Window frames", "Cornici delle finestre", "kcm_kwindecoration", Unsaid},
    {"kwinrc", "org.kde.kdecoration2", "library", "Window frames", "Cornici delle finestre", "kcm_kwindecoration", Unsaid},
    {"kwinrc", "org.kde.kdecoration2", "BorderSize", "Borders of the windows", "Bordi delle finestre", "kcm_kwindecoration", Words, "Normal"},
    {"kwinrc", "org.kde.kdecoration2", "ButtonsOnLeft", "Buttons at the left of the title", "Pulsanti a sinistra del titolo", "kcm_kwindecoration", TitleButtons, "MSE"},
    {"kwinrc", "org.kde.kdecoration2", "ButtonsOnRight", "Buttons at the right of the title", "Pulsanti a destra del titolo", "kcm_kwindecoration", TitleButtons, "HIAX"},
    {"kwinrc", "org.kde.kdecoration2", "*", "Window frames", "Cornici delle finestre", "kcm_kwindecoration"},
    {"kwinrc", "Windows", "FocusPolicy", "How a window becomes active", "Come si attiva una finestra", "kcm_ngwindows", Words, "ClickToFocus"},
    {"kwinrc", "Windows", "AutoRaise", "The window under the pointer comes in front", "La finestra sotto il puntatore viene davanti", "kcm_ngwindows", Switch, "false"},
    {"kwinrc", "Windows", "ElectricBorderMaximize", "A window dragged to the top fills the screen", "Una finestra trascinata in alto riempie lo schermo", "kcm_ngwindows", Switch, "true"},
    {"kwinrc", "Windows", "ElectricBorderTiling", "A window dragged to a side takes half", "Una finestra trascinata di lato ne prende metà", "kcm_ngwindows", Switch, "true"},
    {"kwinrc", "Windows", "TitlebarDoubleClickCommand", "Double click on the title", "Doppio clic sul titolo", "kcm_ngwindows", Words, "Maximize"},
    {"kwinrc", "Windows", "Placement", "Where new windows open", "Dove si aprono le finestre", "kcm_ngwindows", Words, "Centered"},
    {"kwinrc", "TabBox", "LayoutName", "Look of Alt+Tab", "Aspetto di Alt+Tab", "kcm_ngwindows", TabLook, "thumbnail_grid"},
    {"kwinrc", "TabBox", "ShowTabBox", "Windows shown with Alt+Tab", "Finestre che si vedono con Alt+Tab", "kcm_ngwindows", Switch, "true"},
    {"kwinrc", "TabBox", "MinimizedMode", "Minimised windows with Alt+Tab", "Finestre ridotte a icona con Alt+Tab", "kcm_ngwindows", Words, "0"},
    {"kwinrc", "TabBox", "DesktopMode", "Windows with Alt+Tab", "Finestre con Alt+Tab", "kcm_ngwindows", Words, "1"},
    {"kwinrc", "TabBox", "BorderActivate", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Unsaid},
    {"kwinrc", "TabBox", "BorderAlternativeActivate", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Unsaid},
    {"kwinrc", "Effect-overview", "BorderActivate", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Unsaid},
    {"kwinrc", "Effect-overview", "GridBorderActivate", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Unsaid},
    {"kwinrc", "Effect-windowview", "BorderActivate", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Unsaid},
    {"kwinrc", "Effect-windowview", "BorderActivateAll", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Unsaid},
    {"kwinrc", "Effect-windowview", "BorderActivateClass", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Unsaid},
    {"kwinrc", "Plugins", "wobblywindowsEnabled", "Windows that wobble when moved", "Finestre che ondeggiano quando le sposti", "kcm_ngwindows", Switch, "false"},
    {"kwinrc", "Plugins", "diminactiveEnabled", "Windows behind made darker", "Finestre dietro più scure", "kcm_ngwindows", Switch, "false"},
    {"kwinrc", "Plugins", "blurEnabled", "Blur behind the glass", "Sfocatura dietro al vetro", "kcm_ngwindows", Switch, "true"},
    // (the others that do the same: see pages/windows/effects.cpp)
    {"kwinrc", "Plugins", "better_blur_dxEnabled", "Blur behind the glass (Better Blur DX)", "Sfocatura dietro al vetro (Better Blur DX)", "kcm_ngwindows", Switch},
    {"kwinrc", "Plugins", "better_blur_dx_woapiEnabled", "Blur behind the glass (Better Blur DX+)", "Sfocatura dietro al vetro (Better Blur DX+)", "kcm_ngwindows", Switch},
    {"kwinrc", "Plugins", "forceblurEnabled", "Blur behind the glass (Better Blur)", "Sfocatura dietro al vetro (Better Blur)", "kcm_ngwindows", Switch},
    {"kwinrc", "Plugins", "glassEnabled", "Blur behind the glass (Glass)", "Sfocatura dietro al vetro (Glass)", "kcm_ngwindows", Switch},
    {"kwinrc", "Plugins", "blurplusEnabled", "Blur behind the glass (Blur Plus)", "Sfocatura dietro al vetro (Blur Plus)", "kcm_ngwindows", Switch},
    {"kwinrc", "ElectricBorders", "*", "Screen corners and edges", "Angoli e bordi dello schermo", "kcm_ngwindows", Words, "None"},
    {"powerdevilrc", "*/Display", "TurnOffDisplayIdleTimeoutSec", "The screen goes off after", "Lo schermo si spegne dopo", "kcm_ngpower", Seconds},
    {"powerdevilrc", "*/Display", "TurnOffDisplayWhenIdle", "Screen off when unused", "Schermo spento quando non lo usi", "kcm_ngpower", Switch},
    {"powerdevilrc", "*/Display", "DimDisplayIdleTimeoutSec", "The screen dims after", "Lo schermo si attenua dopo", "kcm_powerdevilprofilesconfig", Seconds},
    {"powerdevilrc", "*/Display", "DimDisplayWhenIdle", "Dim screen when unused", "Schermo attenuato quando non lo usi", "kcm_powerdevilprofilesconfig", Switch},
    {"powerdevilrc", "*/SuspendAndShutdown", "AutoSuspendIdleTimeoutSec", "The computer sleeps after", "Il computer si sospende dopo", "kcm_ngpower", Seconds},
    {"powerdevilrc", "*/SuspendAndShutdown", "AutoSuspendAction", "What it does when unused", "Cosa fa quando non lo usi", "kcm_ngpower", Words},
    {"powerdevilrc", "*/SuspendAndShutdown", "LidAction", "When you close the lid", "Quando chiudi il coperchio", "kcm_ngpower", Words},
    {"powerdevilrc", "*/SuspendAndShutdown", "PowerButtonAction", "When you press the power button", "Quando premi il tasto di accensione", "kcm_powerdevilprofilesconfig", Words},
    {"plasmanotifyrc", "Notifications", "PopupPosition", "Where notifications show up", "Dove compaiono le notifiche", "kcm_ngnotifications", Words, "CloseToWidget"},
    {"plasmanotifyrc", "Notifications", "PopupTimeout", "How long notifications stay", "Quanto restano le notifiche", "kcm_ngnotifications", Milliseconds, "5000"},
    {"plasmanotifyrc", "Notifications", "LowPriorityPopups", "Unimportant notifications", "Notifiche poco importanti", "kcm_notifications", Switch, "true"},
    {"plasmanotifyrc", "Notifications", "LowPriorityHistory", "Unimportant notifications kept in the list", "Notifiche poco importanti conservate nell'elenco", "kcm_notifications", Switch, "false"},
    {"plasmanotifyrc", "Notifications", "CriticalInDndMode", "Urgent notifications in do not disturb", "Notifiche urgenti in Non disturbare", "kcm_ngnotifications", Switch, "true"},
    {"krunnerrc", "General", "historyBehavior", "Past searches", "Ricerche passate", "kcm_plasmasearch", Words, "CompletionSuggestion"},
    {"krunnerrc", "General", "RetainPriorSearch", "Open the search with the last one", "Riaprire la ricerca con l'ultima fatta", "kcm_plasmasearch", Switch, "true"},
    {"plasmanotifyrc", "DoNotDisturb", "*", "Do not disturb", "Non disturbare", "kcm_ngnotifications"},
    {"plasma-localerc", "Formats", "LANG", "Region", "Regione", "kcm_regionandlang", Region},
    {"plasma-localerc", "Formats", "LC_TIME", "Way of writing dates and hours", "Modo di scrivere date e ore", "kcm_regionandlang", Region},
    {"plasma-localerc", "Translations", "LANGUAGE", "Language", "Lingua", "kcm_regionandlang", Languages},
    {"ksplashrc", "KSplash", "Theme", "Splash screen", "Schermata di avvio", "kcm_splashscreen", Theme},
    {"ksmserverrc", "General", "loginMode", "Programs open again at login", "Programmi riaperti all'accesso", "kcm_ngsession", Words, "restorePreviousLogout"},
    {"ksmserverrc", "General", "confirmLogout", "Question before leaving", "Domanda prima di uscire", "kcm_ngsession", Switch, "true"},
    {"ksmserverrc", "General", "excludeApps", "Programs never opened again at login", "Programmi da non riaprire mai all'accesso", "kcm_ngsession"},
    {"breezengrc", "Common", "Variant", "Variant of Breeze NG", "Variante di Breeze NG", "kcm_style"},
    {"breezengrc", "Common", "AuroraPanelCorners", "Corners of the panel", "Angoli del pannello", "kcm_style", Points},
    {"breezengrc", "Common", "AuroraBodyOpacity", "Opacity of the windows", "Opacità delle finestre", "kcm_style", Percent},
    {"breezengrc", "Common", "AuroraEdgeLight", "Light on the edges", "Luce sui bordi", "kcm_style", Switch},
    {"breezengrc", "Common", "AuroraEdgeLightAnimated", "Moving light on the edges", "Luce sui bordi in movimento", "kcm_style", Switch},
    {"breezengrc", "Common", "AuroraEdgeLightStrength", "Strength of the light on the edges", "Forza della luce sui bordi", "kcm_style", Percent},
    {"breezengrc", "Common", "ShadowStrength", "Strength of the shadows", "Forza delle ombre", "kcm_style", PercentOf255, "255"},
    {"breezengrc", "Style", "MenuOpacity", "Opacity of the menus", "Opacità dei menu", "kcm_style", Percent, "100"},
    {"kwinrc", "Plugins", "zoomEnabled", "Keys that enlarge the screen", "Tasti che ingrandiscono lo schermo", "kcm_ngaccess", Switch, "true"},
    {"kwinrc", "Plugins", "magnifierEnabled", "Magnifying glass", "Lente d'ingrandimento", "kcm_ngaccess", Switch, "false"},
    {"kwinrc", "Plugins", "invertEnabled", "Inverted colours", "Colori invertiti", "kcm_ngaccess", Switch, "false"},
    {"kwinrc", "Plugins", "colorblindnesscorrectionEnabled", "Colours easier to tell apart", "Colori più facili da distinguere", "kcm_ngaccess", Switch, "false"},
    {"kwinrc", "Plugins", "shakecursorEnabled", "Pointer that grows when shaken", "Puntatore che cresce scuotendolo", "kcm_ngaccess", Switch, "true"},
    {"kwinrc", "Effect-colorblindnesscorrection", "Mode", "Colour that is hard to see", "Colore che si vede male", "kcm_ngaccess", Words, "0"},
    {"kaccessrc", "Keyboard", "StickyKeys", "Keys one at a time", "Tasti uno alla volta", "kcm_ngaccess", Switch, "false"},
    {"kaccessrc", "Keyboard", "SlowKeys", "Keys that count only if held down", "Tasti che valgono solo se tenuti premuti", "kcm_ngaccess", Switch, "false"},
    {"kaccessrc", "Keyboard", "SlowKeysDelay", "How long a key is held down", "Per quanto si tiene premuto un tasto", "kcm_ngaccess", Milliseconds, "500"},
    {"kaccessrc", "Keyboard", "BounceKeys", "The same key pressed twice in a row is ignored", "Lo stesso tasto premuto due volte di fila è ignorato", "kcm_ngaccess", Switch, "false"},
    {"kaccessrc", "Keyboard", "BounceKeysDelay", "Time in which a second press is ignored", "Tempo in cui una seconda pressione è ignorata", "kcm_ngaccess", Milliseconds, "500"},
    {"kaccessrc", "Mouse", "MouseKeys", "Pointer moved with the number pad", "Puntatore mosso con il tastierino numerico", "kcm_ngaccess", Switch, "false"},
    {"kaccessrc", "Bell", "VisibleBell", "Flash instead of the warning sound", "Lampo al posto del suono di avviso", "kcm_ngaccess", Switch, "false"},
    {"kaccessrc", "Bell", "SystemBell", "Warning sound", "Suono di avviso", "kcm_ngaccess", Switch, "true"},
    // a mouse or a touchpad, whose name goes after
    {"kcminputrc", "Libinput/*", "PointerAcceleration", "Speed of the pointer", "Velocità del puntatore", "", Plain, "0"},
    {"kcminputrc", "Libinput/*", "PointerAccelerationProfile", "Pointer that speeds up", "Puntatore che accelera", "", Words},
    {"kcminputrc", "Libinput/*", "NaturalScroll", "Scrolling that follows the fingers", "Scorrimento che segue le dita", "", Switch, "false"},
    {"kcminputrc", "Libinput/*", "ScrollFactor", "Speed of scrolling", "Velocità di scorrimento", "", Plain, "1"},
    {"kcminputrc", "Libinput/*", "ScrollMethod", "How it scrolls", "Come scorre", "", Unsaid},
    {"kcminputrc", "Libinput/*", "TapToClick", "Tap to click", "Clic con un tocco", "", Switch},
    {"kcminputrc", "Libinput/*", "TapAndDrag", "Tap and drag", "Trascinare con un tocco", "", Switch},
    {"kcminputrc", "Libinput/*", "TapDragLock", "Dragging goes on when the finger is lifted", "Il trascinamento continua alzando il dito", "", Switch},
    {"kcminputrc", "Libinput/*", "LmrTapButtonMap", "Click of two and three fingers", "Clic con due e tre dita", "", Unsaid},
    {"kcminputrc", "Libinput/*", "ClickMethod", "How it clicks", "Come fa clic", "", Unsaid},
    {"kcminputrc", "Libinput/*", "DisableWhileTyping", "Touchpad off while typing", "Touchpad spento mentre scrivi", "", Switch, "true"},
    {"kcminputrc", "Libinput/*", "DisableEventsOnExternalMouse", "Touchpad off with a mouse", "Touchpad spento con un mouse", "", Switch, "false"},
    {"kcminputrc", "Libinput/*", "MiddleButtonEmulation", "Middle click with both buttons", "Clic centrale con i due tasti insieme", "", Switch},
    {"kcminputrc", "Libinput/*", "LeftHanded", "For the left hand", "Per la mano sinistra", "", Switch, "false"},
    {"kcminputrc", "Libinput/*", "Enabled", "Device in use", "Dispositivo in uso", "", Switch, "true"},
    // the whole file, for what has no name of its own
    {"kwinrc", "NightColor", "*", nullptr, nullptr, "kcm_nightlight"},
    {"kwinrc", "Plugins", "*", nullptr, nullptr, "kcm_kwin_effects"},
    {"kwinrc", "Effect-overview", "*", nullptr, nullptr, "kcm_kwin_effects"},
    {"kwinrc", "Effect-windowview", "*", nullptr, nullptr, "kcm_kwin_effects"},
    {"kwinrc", "*", "*", nullptr, nullptr, "kcm_kwinoptions"},
    {"kaccessrc", "*", "*", nullptr, nullptr, "kcm_access"},
    {"breezengrc", "*", "*", nullptr, nullptr, "kcm_style"},
    {"kscreenlockerrc", "*", "*", nullptr, nullptr, "kcm_screenlocker"},
    {"powerdevilrc", "*", "*", nullptr, nullptr, "kcm_powerdevilprofilesconfig"},
    {"plasmanotifyrc", "*", "*", nullptr, nullptr, "kcm_notifications"},
    {"plasmarc", "*", "*", nullptr, nullptr, "kcm_desktoptheme"},
    {"krunnerrc", "*", "*", nullptr, nullptr, "kcm_plasmasearch"},
    {"plasma-localerc", "*", "*", nullptr, nullptr, "kcm_regionandlang"},
    {"knighttimerc", "*", "*", nullptr, nullptr, "kcm_nighttime"},
    {"ksplashrc", "*", "*", nullptr, nullptr, "kcm_splashscreen"},
    {"ksmserverrc", "*", "*", nullptr, nullptr, "kcm_smserver"},
};

struct Word {
    const char *key;
    const char *value;
    const char *en;
    const char *it;
};
constexpr Word words[] = {
    {"Mode", "Constant", "always", "sempre"},
    {"Mode", "DarkLight", "in the evening", "di sera"},
    {"Source", "Location", "the sun", "il sole"},
    {"Source", "Times", "hours of your own", "orari tuoi"},
    {"NumLock", "0", "on", "acceso"},
    {"NumLock", "1", "off", "spento"},
    {"NumLock", "2", "as it was", "com'era"},
    {"Mode", "0", "red", "il rosso"},
    {"Mode", "1", "green", "il verde"},
    {"Mode", "2", "blue and yellow", "il blu e il giallo"},
    {"Mode", "3", "only greys", "solo grigi"},
    {"KeyRepeat", "repeat", "repeats", "si ripete"},
    {"KeyRepeat", "nothing", "does nothing more", "non fa altro"},
    {"KeyRepeat", "accent", "offers the accents", "propone gli accenti"},
    {"SwitchMode", "Global", "everywhere", "ovunque"},
    {"SwitchMode", "Window", "in each window", "in ogni finestra"},
    {"SwitchMode", "WinClass", "in each program", "in ogni programma"},
    {"SwitchMode", "Desktop", "in each virtual desktop", "in ogni desktop virtuale"},
    {"FocusPolicy", "ClickToFocus", "with a click", "con un clic"},
    {"FocusPolicy", "FocusFollowsMouse", "with the pointer", "col puntatore"},
    {"FocusPolicy", "FocusUnderMouse", "the one under the pointer", "quella sotto il puntatore"},
    {"FocusPolicy", "FocusStrictlyUnderMouse", "only under the pointer", "solo sotto il puntatore"},
    {"Placement", "Centered", "in the centre", "al centro"},
    {"Placement", "Smart", "where there is room", "dove c'è posto"},
    {"Placement", "Maximizing", "maximised", "a tutto schermo"},
    {"Placement", "Random", "at random", "a caso"},
    {"Placement", "UnderMouse", "under the pointer", "sotto il puntatore"},
    {"Placement", "ZeroCornered", "in the corner", "nell'angolo"},
    {"Placement", "OnMainWindow", "over the program's window", "sopra la finestra del programma"},
    {"TitlebarDoubleClickCommand", "Maximize", "fills the screen", "riempie lo schermo"},
    {"TitlebarDoubleClickCommand", "Minimize", "is minimised", "si riduce a icona"},
    {"TitlebarDoubleClickCommand", "Nothing", "nothing", "niente"},
    {"MinimizedMode", "0", "shown", "si vedono"},
    {"MinimizedMode", "1", "left out", "escluse"},
    {"MinimizedMode", "2", "only those", "solo quelle"},
    {"DesktopMode", "0", "of all the desktops", "di tutte le scrivanie"},
    {"DesktopMode", "1", "of this desktop", "di questa scrivania"},
    {"DesktopMode", "2", "of the other desktops", "delle altre scrivanie"},
    {"XftHintStyle", "hintnone", "none", "nessuna"},
    {"XftHintStyle", "hintslight", "slight", "leggera"},
    {"XftHintStyle", "hintmedium", "medium", "media"},
    {"XftHintStyle", "hintfull", "full", "piena"},
    {"BorderSize", "None", "none", "nessuno"},
    {"BorderSize", "NoSides", "none at the sides", "nessuno ai lati"},
    {"BorderSize", "Tiny", "tiny", "minuscoli"},
    {"BorderSize", "Normal", "normal", "normali"},
    {"BorderSize", "Large", "large", "grandi"},
    {"BorderSize", "VeryLarge", "very large", "molto grandi"},
    {"BorderSize", "Huge", "huge", "enormi"},
    {"BorderSize", "VeryHuge", "very huge", "ancora più grandi"},
    {"BorderSize", "Oversized", "the largest", "i più grandi"},
    {"PopupPosition", "CloseToWidget", "near their icon in the panel", "vicino alla loro icona nel pannello"},
    {"PopupPosition", "TopLeft", "at the top left", "in alto a sinistra"},
    {"PopupPosition", "TopCenter", "at the top", "in alto al centro"},
    {"PopupPosition", "TopRight", "at the top right", "in alto a destra"},
    {"PopupPosition", "Left", "at the left", "a sinistra"},
    {"PopupPosition", "Center", "in the centre", "al centro"},
    {"PopupPosition", "Right", "at the right", "a destra"},
    {"PopupPosition", "BottomLeft", "at the bottom left", "in basso a sinistra"},
    {"PopupPosition", "BottomCenter", "at the bottom", "in basso al centro"},
    {"PopupPosition", "BottomRight", "at the bottom right", "in basso a destra"},
    {"historyBehavior", "Disabled", "not remembered", "non ricordate"},
    {"historyBehavior", "CompletionSuggestion", "suggested", "suggerite"},
    {"historyBehavior", "ImmediateCompletion", "filled in while you type", "completate mentre scrivi"},
    {"PointerAccelerationProfile", "1", "no", "no"},
    {"PointerAccelerationProfile", "2", "yes", "sì"},
    {"loginMode", "restorePreviousLogout", "the ones of the last time", "quelli dell'ultima volta"},
    {"loginMode", "restoreSavedSession", "the ones you saved", "quelli salvati"},
    {"loginMode", "emptySession", "none", "nessuno"},
    {"loginMode", "default", "none", "nessuno"}, // (what Fedora starts from: not one of Plasma's words, so nothing is opened)
    {"*Action", "0", "nothing", "niente"},
    {"*Action", "1", "sleep", "sospensione"},
    {"*Action", "2", "hibernation", "ibernazione"},
    {"*Action", "8", "shut down", "spegnimento"},
    {"*Action", "16", "ask what to do", "chiede cosa fare"},
    {"*Action", "32", "lock the screen", "blocco dello schermo"},
    {"*Action", "64", "screen off", "schermo spento"},
};

bool isMatch(const char *pattern, const QString &text)
{
    const QLatin1String wanted(pattern);
    if (wanted.endsWith("/*"_L1)) {
        return text.startsWith(wanted.chopped(1));
    }
    return wanted == "*"_L1 || (wanted.startsWith(u'*') ? text.endsWith(wanted.mid(1)) : text == wanted);
}

// (a value can be thousands of letters long, or have more lines: an entry stays an entry)
QString brief(const QString &text)
{
    constexpr qsizetype Most = 80;
    const QString line = text.left(Most * 4).simplified();
    if (line.size() <= Most) {
        return text.size() > Most * 4 ? line + u'…' : line;
    }
    qsizetype end = Most - 1;
    if (line.at(end - 1).isHighSurrogate()) {
        --end;
    }
    return line.left(end).trimmed() + u'…';
}

QString onOff(const QString &text)
{
    static const QStringList yes{u"true"_s, u"1"_s, u"on"_s, u"yes"_s};
    return yes.contains(text.toLower()) ? t("on", "sì") : t("off", "no");
}

QString seconds(double value)
{
    if (value < 0) {
        return t("never", "mai");
    }
    const auto number = [](double number) {
        return QLocale().toString(number, 'g', 4);
    };
    if (value >= 60) {
        const double minutes = value / 60;
        return number(minutes) + (minutes == 1 ? t(" minute", " minuto") : t(" minutes", " minuti"));
    }
    return number(value) + (value == 1 ? t(" second", " secondo") : t(" seconds", " secondi"));
}

// the name a thing gives itself in its metadata.json, in the user's language; its id when it is not installed any more
QString metadataName(const QString &path, const QString &id)
{
    const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation, path);
    const QString name = file.isEmpty() ? QString() : KPluginMetaData::fromJsonFile(file).name();
    return name.isEmpty() ? id : name;
}

// the same, for the things that have it in a file of KConfig's kind
QString configName(const QString &path, const QString &group, const QString &id)
{
    const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation, path);
    const QString name = file.isEmpty() ? QString() : KConfig(file, KConfig::SimpleConfig).group(group).readEntry("Name", QString());
    return name.isEmpty() ? id : name;
}

QString lookName(const QString &id)
{
    return metadataName(u"plasma/look-and-feel/"_s + id + u"/metadata.json"_s, id);
}

QString effectName(const QString &id)
{
    for (const QString &path : {u"kwin/builtin-effects/%1.json"_s, u"kwin/effects/%1/metadata.json"_s, u"kwin/scripts/%1/metadata.json"_s}) {
        const QString name = metadataName(path.arg(id), QString());
        if (!name.isEmpty()) {
            return name;
        }
    }
    const QString name = KPluginMetaData::findPluginById(u"kwin/effects/plugins"_s, id).name();
    return name.isEmpty() ? id : name;
}

// "61,174,233" as KDE writes it, or "#3daee9"
QColor colourOf(const QString &text)
{
    const QStringList parts = text.split(u',');
    return parts.size() >= 3 ? QColor(parts.at(0).toInt(), parts.at(1).toInt(), parts.at(2).toInt()) : QColor(text);
}

// (the page shows the colour itself beside it: this is for who cannot tell it by eye)
QString colourName(const QColor &colour)
{
    if (!colour.isValid()) {
        return {};
    }
    const int light = colour.lightness();
    if (colour.hslSaturation() < 30 || light < 25 || light > 240) {
        return light < 50 ? t("black", "nero") : light > 220 ? t("white", "bianco") : t("grey", "grigio");
    }
    const int hue = colour.hslHue();
    return hue < 15 || hue >= 345 ? t("red", "rosso")
        : hue < 45                ? t("orange", "arancione")
        : hue < 70                ? t("yellow", "giallo")
        : hue < 160               ? t("green", "verde")
        : hue < 190               ? t("turquoise", "turchese")
        : hue < 215               ? t("light blue", "azzurro")
        : hue < 255               ? t("blue", "blu")
        : hue < 290               ? t("purple", "viola")
                                  : t("pink", "rosa");
}

// "it,us" as the keyboard's own list calls them, translated by its own catalogue
QString layoutNames(const QString &text)
{
    static const QHash<QString, QByteArray> names = [] {
        QHash<QString, QByteArray> names;
        QFile file(u"/usr/share/X11/xkb/rules/base.lst"_s);
        if (!file.open(QIODevice::ReadOnly)) {
            return names;
        }
        bool layouts = false;
        while (!file.atEnd()) {
            const QByteArray line = file.readLine().trimmed();
            if (line.startsWith('!')) {
                layouts = line == "! layout";
            } else if (const qsizetype space = line.indexOf(' '); layouts && space > 0) {
                names.insert(QString::fromLatin1(line.left(space)), line.mid(space).trimmed());
            }
        }
        bind_textdomain_codeset("xkeyboard-config", "UTF-8");
        return names;
    }();
    QStringList list;
    const QStringList codes = text.split(u',', Qt::SkipEmptyParts);
    for (const QString &code : codes) {
        const QByteArray name = names.value(code);
        list.append(name.isEmpty() ? code : QString::fromUtf8(dgettext("xkeyboard-config", name.constData())));
    }
    return list.join(u", "_s);
}

// the letters of KDE's window frames, one for each button
QString buttonNames(const QString &text)
{
    QStringList list;
    for (const QChar letter : text) {
        switch (letter.unicode()) {
        case 'M':
            list << t("icon", "icona");
            break;
        case 'N':
            list << t("menu", "menu");
            break;
        case 'S':
            list << t("on every desktop", "su tutti i desktop");
            break;
        case 'H':
            list << t("help", "aiuto");
            break;
        case 'I':
            list << t("minimise", "riduci");
            break;
        case 'A':
            list << t("maximise", "ingrandisci");
            break;
        case 'X':
            list << t("close", "chiudi");
            break;
        case 'F':
            list << t("keep above", "tieni sopra");
            break;
        case 'B':
            list << t("keep below", "tieni sotto");
            break;
        case 'L':
            list << t("roll up", "arrotola");
            break;
        case '_':
            break; // (a space)
        case 'E':
            list << t("hide from recordings", "nascondi dalle registrazioni");
            break;
        default:
            return {};
        }
    }
    return list.isEmpty() ? t("none", "nessuno") : list.join(u", "_s);
}

QString regionName(const QString &text)
{
    const QLocale locale(text.section(u'.', 0, 0));
    if (locale.language() == QLocale::C) {
        return {};
    }
    return locale.nativeTerritoryName() + u" ("_s + locale.nativeLanguageName() + u')';
}

QString languageNames(const QString &text)
{
    QStringList list;
    const QStringList codes = text.split(u':', Qt::SkipEmptyParts);
    for (const QString &code : codes) {
        const QLocale locale(code);
        if (locale.language() == QLocale::C) {
            return {};
        }
        list.append(locale.nativeLanguageName());
    }
    return list.join(u", "_s);
}

QString numberText(double value)
{
    return QLocale().toString(value, 'g', 4);
}

QString appName(const QString &id)
{
    // (a browser can be set as a command, "!firefox"; Konsole is there by its command alone)
    const QString plain = id.startsWith(u'!') ? id.mid(1) : id;
    QString file = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, plain.endsWith(".desktop"_L1) ? plain : plain + u".desktop"_s);
    if (file.isEmpty()) {
        file = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, u"org.kde."_s + plain + u".desktop"_s);
    }
    const QString name = file.isEmpty() ? QString() : KDesktopFile(file).readName();
    return name.isEmpty() ? id : name;
}

QString fontName(const QString &text)
{
    // "family,size,...,weight,...": QFont's own form
    const QStringList parts = text.split(u',');
    if (parts.size() < 5) {
        return text;
    }
    // (400 is the normal weight; the forms before Qt 6 count otherwise, and have fewer parts)
    const int weight = parts.size() >= 16 ? parts.at(4).toInt() : 400;
    const QString heavy = weight >= 600 ? t(", bold", ", grassetto") : weight >= 500 ? t(", medium", ", medio") : QString();
    return parts.at(0) + u' ' + parts.at(1) + heavy;
}

// empty: it cannot be said in plain words
QString shown(const QString &raw, const QString &key, Format format)
{
    const QString text = unescaped(raw);
    bool number = false;
    const double value = text.toDouble(&number);
    switch (format) {
    case Switch:
        return onOff(text);
    case Minutes:
        return number ? (value <= 0 ? t("never", "mai") : seconds(value * 60)) : text;
    case Seconds:
        return number ? seconds(value) : text;
    case Milliseconds:
        return number ? seconds(value / 1000) : text;
    case Theme:
        return lookName(text);
    case App:
        return appName(text);
    case Font:
        return fontName(text);
    case Kelvin:
        return text + u" K"_s;
    case Points:
        return number && value < 0 ? t("the standard one", "valore predefinito") : text + u" px"_s;
    case Colour:
        return colourName(colourOf(text));
    case Percent:
    case PercentOf255:
        // (-1: as the theme has it)
        return !number ? QString() : value < 0 ? t("the theme's own", "quella del tema") : QString::number(qRound(format == Percent ? value : value / 2.55)) + u'%';
    case OutOfTen:
        return number ? t("%1 out of 10", "%1 su 10").arg(numberText(value)) : QString();
    case PerSecond:
        return number ? t("%1 a second", "%1 al secondo").arg(numberText(value)) : QString();
    case Speed:
        return !number ? QString() : value <= 0 ? t("none", "nessuna") : value == 1 ? t("normal", "normale") : t("%1 times the normal one", "%1 volte quella normale").arg(numberText(value));
    case TimeOfDay: {
        const QTime time = QTime::fromString(text, Qt::ISODate);
        return time.isValid() ? QLocale().toString(time, QLocale::ShortFormat) : QString();
    }
    case Icons:
    case Cursors:
        return configName(u"icons/"_s + text + u"/index.theme"_s, u"Icon Theme"_s, text);
    case Colours:
        return configName(u"color-schemes/"_s + text + u".colors"_s, u"General"_s, text);
    case PanelStyle:
        return metadataName(u"plasma/desktoptheme/"_s + text + u"/metadata.json"_s, text);
    case WidgetStyle:
        return configName(u"kstyle/themes/"_s + text.toLower() + u".themerc"_s, u"Misc"_s, text);
    case Sounds:
        return configName(u"sounds/"_s + text + u"/index.theme"_s, u"Sound Theme"_s, text);
    case TabLook: {
        const QString name = metadataName(u"kwin/tabbox/"_s + text + u"/metadata.json"_s, QString());
        return name.isEmpty() ? lookName(text) : name;
    }
    case Region:
        return regionName(text);
    case Languages:
        return languageNames(text);
    case Layouts:
        return layoutNames(text);
    case TitleButtons:
        return buttonNames(text);
    case Unsaid:
        return {};
    case Words:
        for (const Word &word : words) {
            if (isMatch(word.key, key) && text == QLatin1String(word.value)) {
                return t(word.en, word.it);
            }
        }
        return {};
    case Plain:
        break;
    }
    if (text == "true"_L1 || text == "false"_L1) {
        return onOff(text);
    }
    static const QRegularExpression decimal(u"^-?\\d{1,6}\\.\\d+$"_s);
    return decimal.match(text).hasMatch() ? numberText(value) : text;
}

QString valueText(const Value &value, const QString &key, Format format, const char *standard)
{
    if (!value.present || value.deleted()) {
        return standard ? shown(QLatin1String(standard), key, format) : t("the standard one", "valore predefinito");
    }
    return value.raw.isEmpty() ? (format == TitleButtons ? t("none", "nessuno") : t("empty", "vuoto")) : brief(shown(value.raw, key, format));
}

// "Meta+E" out of a shortcut's value
QString shortcutText(const Value &value, const Value &other)
{
    QString keys = value.present ? splitList(value.raw).value(0) : splitList(other.raw).value(1);
    if (!value.present && keys.isEmpty()) {
        return t("the standard one", "quella predefinita");
    }
    return keys.isEmpty() || keys == "none"_L1 ? t("none", "nessuna") : keys.replace(u'\t', t(" or ", " o "));
}
}

QVariantMap NgNames::describe(const Change &change, bool battery)
{
    const QString file = Policy::baseName(change.file);
    const QString technical = change.file + u" › "_s + QString(change.group).replace(GroupSeparator, " › "_L1) + u" › "_s + change.key;
    QVariantMap map{{u"technical"_s, technical}, {u"tooLong"_s, change.tooLong}};

    if (file == "kglobalshortcutsrc"_L1) {
        const bool program = change.group.startsWith("services"_L1);
        QString action;
        if (program) {
            const QString id = change.group.section(GroupSeparator, 1, 1);
            action = appName(id);
            if (change.key != "_launch"_L1) {
                action += u" ("_s + change.key + u')';
            }
        } else {
            const auto nameIn = [](const Value &value) {
                const QStringList parts = splitList(value.raw);
                return parts.size() > 2 ? parts.mid(2).join(u',') : QString();
            };
            action = nameIn(change.after);
            if (action.isEmpty()) {
                action = nameIn(change.before);
            }
            if (action.isEmpty()) {
                action = change.key;
            }
        }
        map.insert(u"title"_s, t("Shortcut for “%1”", "Scorciatoia per «%1»").arg(brief(action)));
        map.insert(u"to"_s, brief(shortcutText(change.after, change.before)));
        map.insert(u"from"_s, brief(shortcutText(change.before, change.after)));
        map.insert(u"page"_s, u"kcm_keys"_s);
        map.insert(u"rank"_s, 40);
        return map;
    }

    QString group = change.group;
    group.replace(GroupSeparator, u'/');
    int rank = 0;
    const Name *found = nullptr;
    for (const Name &name : table) {
        ++rank;
        if (isMatch(name.file, file) && isMatch(name.group, group) && isMatch(name.key, change.key)) {
            found = &name;
            break;
        }
    }
    const Format format = found ? found->format : Plain;
    const char *standard = found ? found->standard : nullptr;
    const QString to = valueText(change.after, change.key, format, standard);
    const QString from = valueText(change.before, change.key, format, standard);
    map.insert(u"to"_s, to);
    map.insert(u"from"_s, from);
    if (to.isEmpty() || from.isEmpty()) {
        map.insert(u"many"_s, true); // (only the title: the values would be codes)
    }
    if (format == Colour) {
        const auto add = [&map](const QString &name, const Value &value) {
            if (const QColor colour = colourOf(unescaped(value.raw)); value.present && !value.deleted() && colour.isValid()) {
                map.insert(name, colour);
            }
        };
        add(u"toColour"_s, change.after);
        add(u"fromColour"_s, change.before);
    }
    map.insert(u"page"_s, found ? QString::fromLatin1(found->page) : QString());
    map.insert(u"rank"_s, found && found->en ? rank : 1000 + rank);

    QString title;
    if (file == "kcminputrc"_L1 && group.startsWith("Libinput/"_L1)) {
        // [Libinput][vendor][product][name of the device]
        const QString device = brief(group.section(u'/', 3));
        title = found && found->en ? t(found->en, found->it) + u" ("_s + device + u')' : t("Setting “%1” of %2", "Impostazione «%1» di %2").arg(change.key, device);
        // (what the page "Mouse & touchpad" does not have is on KDE's)
        static const QStringList ours{u"PointerAcceleration"_s, u"ScrollFactor"_s, u"NaturalScroll"_s, u"TapToClick"_s, u"DisableWhileTyping"_s, u"DisableEventsOnExternalMouse"_s, u"LeftHanded"_s, u"Enabled"_s};
        const bool touchpad = group.contains("touchpad"_L1, Qt::CaseInsensitive);
        // (ours turns a mouse on again, never off)
        const bool stick = group.contains("trackpoint"_L1, Qt::CaseInsensitive) || group.contains("stick"_L1, Qt::CaseInsensitive);
        const bool mouseOff = change.key == "Enabled"_L1 && change.after.raw == "false"_L1 && !touchpad && !stick;
        const bool redrawn = ours.contains(change.key) && !(touchpad && change.key == "LeftHanded"_L1) && !mouseOff;
        map.insert(u"page"_s, redrawn ? u"kcm_ngpointer"_s : touchpad ? u"kcm_touchpad"_s : u"kcm_mouse"_s);
    } else if (found && found->en) {
        title = t(found->en, found->it);
        if (file == "powerdevilrc"_L1) {
            const QString when = group.section(u'/', 0, 0);
            title += when == "AC"_L1 ? (battery ? t(" (plugged in)", " (collegato)") : QString()) : when == "Battery"_L1 ? t(" (on battery)", " (a batteria)") : t(" (battery low)", " (batteria scarica)");
            if (when == "LowBattery"_L1) {
                map.insert(u"page"_s, u"kcm_powerdevilprofilesconfig"_s); // (our page leaves the low battery to KDE's)
            }
        } else if (change.key != "theme"_L1 && QLatin1String(found->key) == "*"_L1) {
            // (many keys with one name: the values alone would not say which)
            map.insert(u"many"_s, true);
        }
    } else if (file == "kdeglobals"_L1 && change.group.startsWith("Color"_L1)) {
        title = t("Colours", "Colori");
        map.insert(u"many"_s, true);
        map.insert(u"page"_s, u"kcm_colors"_s);
        map.insert(u"rank"_s, 45);
    } else if (file == "kwinrc"_L1 && group == "Plugins"_L1 && change.key.endsWith("Enabled"_L1)) {
        title = t("Desktop effect “%1”", "Effetto del desktop «%1»").arg(effectName(change.key.chopped(7)));
        map.insert(u"rank"_s, 90);
    } else if (file == "plasmanotifyrc"_L1 && (group.startsWith("Applications/"_L1) || group.startsWith("Services/"_L1))) {
        const QString what = change.key == "ShowPopups"_L1 ? t("shown on the screen", "mostrate sullo schermo")
            : change.key == "ShowPopupsInDndMode"_L1       ? t("shown in do not disturb too", "mostrate anche in Non disturbare")
            : change.key == "ShowInHistory"_L1             ? t("kept in the list", "conservate nell'elenco")
            : change.key == "ShowBadges"_L1                ? t("counted on the app's icon", "contate sull'icona dell'app")
                                                           : change.key;
        const QString sender = group.section(u'/', 1, 1);
        title = sender == "@other"_L1 ? t("Notifications of all the other apps, %1", "Notifiche di tutte le altre app, %1").arg(what)
                                      : t("Notifications of %1, %2", "Notifiche di %1, %2").arg(appName(sender), what);
        map.insert(u"page"_s, u"kcm_ngnotifications"_s);
        // (what KDE does when nothing is set)
        const auto text = [&change](const Value &value) {
            return value.present && !value.deleted() ? brief(shown(value.raw, change.key, Plain)) : change.key == "ShowPopupsInDndMode"_L1 ? onOff(u"false"_s) : onOff(u"true"_s);
        };
        map.insert(u"to"_s, text(change.after));
        map.insert(u"from"_s, text(change.before));
    } else {
        title = t("Setting “%1”", "Impostazione «%1»").arg(change.key);
    }
    map.insert(u"title"_s, brief(title));
    return map;
}
