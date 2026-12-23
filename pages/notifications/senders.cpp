/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "senders.h"

#include <KApplicationTrader>
#include <KConfig>
#include <KConfigGroup>
#include <KService>

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
QStringList folders()
{
    const auto shared = [](const QString &name) {
        return QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, name, QStandardPaths::LocateDirectory);
    };
    QStringList found = shared(u"knotifications6"_s);
    // (Flatpaks keep theirs to themselves)
    for (const QString &root : {u"/var/lib/flatpak/app"_s, QString(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/flatpak/app"_s)}) {
        const auto apps = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &app : apps) {
            const QString folder = root + u'/' + app + u"/current/active/files/share/knotifications6"_s;
            if (QFileInfo::exists(folder)) {
                found.append(folder);
            }
        }
    }
    return found + shared(u"knotifications5"_s);
}

// The app one opens, for a file of events that names none, or one that is not there: KDE Connect names none, KMail its old
// name
KService::Ptr launcher(const QString &events, const QString &desktop)
{
    for (const QString &base : {desktop, events, QString(u"org.kde."_s + events)}) {
        for (const QString &name : {base, QString(base + u".app"_s)}) {
            if (const KService::Ptr service = base.isEmpty() ? KService::Ptr() : KService::serviceByDesktopName(name); service && !service->noDisplay()) {
                return service;
            }
        }
    }
    return {};
}

Sender fromService(const KService::Ptr &service)
{
    return {.id = u"app/"_s + service->desktopEntryName(), .name = service->name(), .icon = service->icon(), .events = {}};
}
}

QList<Sender> Senders::all(const KConfig &config)
{
    QList<Sender> senders;
    QSet<QString> files;
    QSet<QString> ids;
    const auto add = [&senders, &ids](const Sender &sender) {
        if (!ids.contains(sender.id)) {
            ids.insert(sender.id);
            senders.append(sender);
        }
    };

    const QStringList all = folders();
    for (const QString &folder : all) {
        const auto found = QDir(folder).entryInfoList({u"*.notifyrc"_s}, QDir::Files);
        for (const QFileInfo &file : found) {
            if (files.contains(file.fileName())) {
                continue; // (the first one wins)
            }
            files.insert(file.fileName());
            // (all its copies, as KDE's page reads them; a Flatpak's is found by its path only)
            KConfig described(file.fileName(), KConfig::NoGlobals);
            QStringList copies = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, file.dir().dirName() + u'/' + file.fileName());
            std::reverse(copies.begin(), copies.end());
            described.addConfigSources(copies.isEmpty() ? QStringList{file.filePath()} : copies);
            const KConfigGroup global = described.group(u"Global"_s);
            const QString events = file.fileName().chopped(9);
            const QString desktop = global.readEntry("DesktopEntry");
            Sender sender{.id = desktop.isEmpty() ? QString(u"service/"_s + events) : QString(u"app/"_s + desktop),
                          .name = global.readEntry("Name"),
                          .icon = global.readEntry("IconName"),
                          .events = events};
            const KService::Ptr named = desktop.isEmpty() ? KService::Ptr() : KService::serviceByDesktopName(desktop);
            const KService::Ptr service = named ? named : launcher(events, desktop);
            sender.system = !service || service->noDisplay();
            if (!sender.system) {
                // (Plasma knows an app by the entry that is there: what is written for the other has no effect)
                if (!desktop.isEmpty() && !named) {
                    sender.id = u"app/"_s + service->desktopEntryName();
                }
                sender.name = service->name();
                sender.icon = service->icon();
            }
            if (sender.name.isEmpty()) {
                sender.name = global.readEntry("Comment", events);
            }
            add(sender);
        }
    }
    const auto services = KApplicationTrader::query([](const KService::Ptr &app) {
        return !app->noDisplay() && app->property<bool>(u"X-GNOME-UsesNotifications"_s);
    });
    for (const KService::Ptr &service : services) {
        add(fromService(service));
    }
    // (Plasma notes the apps that have sent one; those that are gone since are of no use)
    const QStringList seen = config.group(u"Applications"_s).groupList();
    for (const QString &id : seen) {
        if (const KService::Ptr service = KService::serviceByDesktopName(id); service && !service->noDisplay()) {
            Sender sender = fromService(service);
            sender.id = u"app/"_s + id;
            add(sender);
        }
    }

    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    std::sort(senders.begin(), senders.end(), [&collator](const Sender &a, const Sender &b) {
        return collator.compare(a.name, b.name) < 0;
    });
    senders.append({.id = Other, .name = {}, .icon = u"applications-other"_s, .events = {}, .other = true});
    return senders;
}
