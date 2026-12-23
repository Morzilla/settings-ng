/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "parts.h"

#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <iterator>

using namespace Qt::StringLiterals;

namespace NgSession
{
namespace
{
constexpr Part parts[] = {
    {"at-spi-dbus-bus", "Help for screen readers", "Aiuto per i lettori dello schermo", "Lets programs that read the screen know what is on it", "Fa sapere ai programmi che leggono lo schermo cosa c'è scritto"},
    {"baloo_file", "Search inside files", "Ricerca nei file", "Keeps the list of your files ready for the search", "Tiene pronto l'elenco dei tuoi file per la ricerca"},
    {"geoclue-demo-agent", "Where you are", "Dove ti trovi", "Lets apps ask for your position, if you allow it", "Permette alle app di chiedere la tua posizione, se vuoi"},
    {"gmenudbusmenuproxy", "Menus of GNOME's apps", "Menu delle app di GNOME", "Shows them in the menu bar of the panel", "Li mostra nella barra dei menu del pannello"},
    {"kaccess", "Help with the keyboard", "Aiuti per la tastiera", "Keys one at a time and the other helps of “Accessibility”", "Tasti uno alla volta e gli altri aiuti di «Accessibilità»"},
    {"kxkb2locale1", "Keyboard language", "Lingua della tastiera", "Tells the rest of the system which one you use", "Dice al resto del sistema quale usi"},
    {"liveinst-setup", "Fedora installer", "Installazione di Fedora", "Only does something on a disc to try Fedora from", "Fa qualcosa solo su un disco per provare Fedora"},
    {"localsearch-3", "Search inside files (GNOME)", "Ricerca nei file (GNOME)", "Used by GNOME's apps", "La usano le app di GNOME"},
    {"ng-recent-status", "Recent files", "File recenti", "Says in the panel whether the list of recent files works", "Dice nel pannello se l'elenco dei file recenti funziona"},
    {"orca-autostart", "Screen reader", "Lettore dello schermo", "Reads the screen aloud, if it is on", "Legge lo schermo ad alta voce, se è attivo"},
    {"org.freedesktop.problems.applet", "Reports of errors", "Segnalazione degli errori", "Tells you when a program has crashed", "Ti avvisa quando un programma si è bloccato"},
    {"org.kde.discover.notifier", "Notice of updates", "Avviso degli aggiornamenti", "Tells you when there are updates to install", "Ti dice quando ci sono aggiornamenti da installare"},
    {"org.kde.kalendarac", "Calendar reminders", "Promemoria del calendario", "Warns you before your appointments", "Ti avvisa prima degli appuntamenti"},
    {"org.kde.kdeconnect.daemon", nullptr, nullptr, "Keeps the phone and the computer together", "Tiene insieme telefono e computer"},
    {"org.kde.kunifiedpush-distributor", "Notifications from the internet", "Notifiche da internet", "Brings them to the apps that are closed", "Le porta alle app che sono chiuse"},
    {"org.kde.plasma-fallback-session-restore", "Programs open again", "Programmi riaperti", "Opens again what was open: see “When you log in”, below", "Riapre quello che era aperto: vedi «Quando accedi», più sotto", "nothing opens again by itself", "non si riapre più niente da solo"},
    {"org.kde.plasmashell", "The desktop", "Il desktop", "The panel, the wallpaper, the menu", "Il pannello, lo sfondo, il menu", "there is no panel and no menu", "non ci sono pannello né menu"},
    {"org.kde.xwaylandvideobridge", "Screen sharing for older apps", "Condivisione dello schermo per app vecchie", "Lets them show your screen in a call", "Permette loro di mostrare il tuo schermo in chiamata"},
    {"pam_kwallet_init", "Saved passwords", "Password salvate", "Opens them with the password you log in with", "Le apre con la password con cui accedi", "you are asked for one more password", "ti viene chiesta una password in più"},
    {"polkit-kde-authentication-agent-1", "Requests for your password", "Richieste della password", "The window that asks for it when something needs permission", "La finestra che la chiede quando serve un permesso", "you cannot install programs or change the system", "non puoi installare programmi né cambiare il sistema"},
    {"powerdevil", "Power and battery", "Energia e batteria", "Sleep, brightness, low battery", "Sospensione, luminosità, batteria scarica", "the computer does not sleep by itself and does not warn of a low battery", "il computer non si sospende da solo e non avvisa se la batteria è scarica"},
    {"spice-vdagent", "Virtual machine (SPICE)", "Macchina virtuale (SPICE)", "Only does something if this computer is a virtual one", "Fa qualcosa solo se questo computer è virtuale"},
    {"vboxclient", "Virtual machine (VirtualBox)", "Macchina virtuale (VirtualBox)", "Only does something if this computer is a virtual one", "Fa qualcosa solo se questo computer è virtuale"},
    {"vmware-user", "Virtual machine (VMware)", "Macchina virtuale (VMware)", "Only does something if this computer is a virtual one", "Fa qualcosa solo se questo computer è virtuale"},
    {"xdg-user-dirs", "Names of your folders", "Nomi delle tue cartelle", "Documents, Pictures, Music… in your language", "Documenti, Immagini, Musica… nella tua lingua"},
    {"xembedsniproxy", "Icons of older apps", "Icone delle app vecchie", "Shows them near the clock", "Le mostra vicino all'orologio"},
};
}

const Part *partOf(const QString &id)
{
    const auto found = std::ranges::find_if(parts, [&id](const Part &part) {
        return id == QLatin1StringView(part.id);
    });
    return found != std::end(parts) ? found : nullptr;
}

bool idleHere(const QString &id, const QString &root)
{
    if (id == "liveinst-setup"_L1) {
        // (what its own script looks for)
        return !QFileInfo::exists(root + "/dev/mapper/live-base"_L1) && !QFileInfo::exists(root + "/dev/mapper/live-osimg-min"_L1);
    }
    const bool box = id == "vboxclient"_L1, ware = id == "vmware-user"_L1, spice = id == "spice-vdagent"_L1;
    if (!box && !ware && !spice) {
        return false;
    }
    QByteArray machine;
    for (const auto name : {"/sys/class/dmi/id/sys_vendor"_L1, "/sys/class/dmi/id/product_name"_L1}) {
        if (QFile file(root + name); file.open(QIODevice::ReadOnly)) {
            machine += file.read(200).toLower() + ' ';
        }
    }
    if (machine.trimmed().isEmpty()) {
        return false;
    }
    return !(box ? machine.contains("virtualbox") : ware ? machine.contains("vmware") : machine.contains("qemu") || machine.contains("kvm") || machine.contains("red hat") || machine.contains("ovirt"));
}
}
