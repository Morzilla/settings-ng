/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "tellers.h"
#include "policy.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDebug>
#include <QKeySequence>
#include <QRegularExpression>
#include <QSet>

using namespace Qt::StringLiterals;

namespace NgHistory
{
// a key sequence on the bus, as KDE's shortcuts service wants it: four numbers
struct Keys4 {
    QList<int> keys;
};
QDBusArgument &operator<<(QDBusArgument &argument, const Keys4 &sequence)
{
    argument.beginStructure();
    argument << sequence.keys;
    argument.endStructure();
    return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, Keys4 &sequence)
{
    argument.beginStructure();
    argument >> sequence.keys;
    argument.endStructure();
    return argument;
}
}
Q_DECLARE_METATYPE(NgHistory::Keys4)

namespace NgHistory
{
namespace
{
using ConfigNotice = QHash<QString, QByteArrayList>;

void signal(const QString &path, const QString &interface, const QString &name, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createSignal(path, interface, name);
    message.setArguments(arguments);
    QDBusConnection::sessionBus().send(message);
}

// a call to a program only if it runs: an undo starts nothing
void call(const QString &service, const QString &path, const QString &interface, const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setAutoStartService(false);
    message.setArguments(arguments);
    QDBusConnection::sessionBus().send(message);
}

// KGlobalSettings' old signal, which KDE's platform theme, the styles and KWin still listen to
void globalSettings(int type, int argument = 0)
{
    signal(u"/KGlobalSettings"_s, u"org.kde.KGlobalSettings"_s, u"notifyChange"_s, {type, argument});
}

QList<Keys4> keysOf(const QString &text)
{
    QList<Keys4> list;
    const QStringList parts = text.split(u'\t', Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QKeySequence sequence = QKeySequence::fromString(part, QKeySequence::PortableText);
        if (part == "none"_L1 || sequence.isEmpty()) {
            continue;
        }
        Keys4 keys;
        for (int i = 0; i < 4; ++i) {
            keys.keys.append(i < sequence.count() ? sequence[i].toCombined() : 0);
        }
        list.append(keys);
    }
    return list;
}

bool isTrue(const Value &value)
{
    return value.raw == "true"_L1 || value.raw == "1"_L1 || value.raw == "on"_L1 || value.raw == "yes"_L1;
}
}

bool askForShortcuts(const QList<Change> &changes)
{
    static const QString service = u"org.kde.kglobalaccel"_s;
    qDBusRegisterMetaType<Keys4>();
    qDBusRegisterMetaType<QList<Keys4>>();
    auto bus = QDBusConnection::sessionBus();
    const auto registered = bus.interface() ? bus.interface()->isServiceRegistered(service) : QDBusReply<bool>();
    if (!registered.isValid() || !registered.value()) {
        return true; // (nobody holds them: the file is enough)
    }
    const auto ask = [&bus](const QString &method, const QStringList &action, QList<Keys4> *keys) {
        QDBusMessage message = QDBusMessage::createMethodCall(service, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, method);
        message << action;
        const QDBusReply<QList<Keys4>> reply = bus.call(message, QDBus::Block, 2000);
        if (!reply.isValid()) {
            qWarning() << "the shortcuts service does not answer" << method << action << reply.error().message();
            return false;
        }
        *keys = reply.value();
        return true;
    };
    const auto set = [](const QStringList &action, const QList<Keys4> &keys) {
        QDBusMessage message = QDBusMessage::createMethodCall(service, u"/kglobalaccel"_s, u"org.kde.KGlobalAccel"_s, u"setForeignShortcutKeys"_s);
        message << action << QVariant::fromValue(keys);
        return message;
    };

    // all the questions first: until they are answered nothing has changed
    struct Step {
        QStringList action;
        QList<Keys4> now;
        QList<Keys4> wanted;
    };
    QList<Step> steps;
    for (const Change &change : changes) {
        if (change.file != "kglobalshortcutsrc"_L1) {
            continue;
        }
        const bool program = change.group.startsWith("services"_L1);
        const QString component = program ? change.group.section(GroupSeparator, 1, 1) : change.group;
        Step step{{component, change.key, component, change.key}, {}, {}};
        if (!ask(u"shortcutKeys"_s, step.action, &step.now)) {
            return false;
        }
        if (change.after.present && !change.after.deleted()) {
            step.wanted = keysOf(splitList(change.after.raw).value(0));
        } else if (!ask(u"defaultShortcutKeys"_s, step.action, &step.wanted)) { // (not in the file: the keys it has by itself)
            return false;
        }
        steps.append(step);
    }
    for (qsizetype i = 0; i < steps.size(); ++i) {
        const QDBusMessage reply = bus.call(set(steps.at(i).action, steps.at(i).wanted), QDBus::Block, 2000);
        if (reply.type() == QDBusMessage::ErrorMessage) {
            qWarning() << "the shortcuts service refused" << steps.at(i).action << reply.errorMessage();
            // As they were, this one too: when it was only late, it will still do what it was asked. No answer is waited
            // for: it takes them in order.
            for (qsizetype back = i; back >= 0; --back) {
                bus.send(set(steps.at(back).action, steps.at(back).now));
            }
            return false;
        }
    }
    return true;
}

bool tellPrograms(const QList<Change> &changes)
{
    qDBusRegisterMetaType<QByteArrayList>();
    qDBusRegisterMetaType<ConfigNotice>();

    QHash<QString, ConfigNotice> notices;
    QSet<QString> files;
    bool fonts = false;
    bool colours = false;
    bool style = false;
    bool icons = false;
    bool cursor = false;
    QHash<QString, bool> effects;
    for (const Change &change : changes) {
        const QString file = Policy::baseName(change.file);
        files.insert(file);
        notices[file][change.group].append(change.key.toUtf8());
        if (file == "kdeglobals"_L1) {
            static const QStringList fontKeys{u"font"_s, u"menuFont"_s, u"toolBarFont"_s, u"smallestReadableFont"_s, u"fixed"_s, u"activeFont"_s};
            fonts = fonts || fontKeys.contains(change.key);
            colours = colours || change.group.startsWith("Color"_L1) || change.group == "WM"_L1 || change.key.startsWith("ColorScheme"_L1)
                || change.key.contains("AccentColor"_L1) || change.key.contains("contrast"_L1, Qt::CaseInsensitive);
            style = style || change.key == "widgetStyle"_L1;
            icons = icons || change.group == "Icons"_L1;
        } else if (file == "kcminputrc"_L1) {
            cursor = cursor || change.group == "Mouse"_L1;
        } else if (file == "kwinrc"_L1 && change.group == "Plugins"_L1 && change.key.endsWith("Enabled"_L1)) {
            // (not there: as KWin decides by itself, at the next start)
            if (change.after.present && !change.after.deleted()) {
                effects.insert(change.key.chopped(7), isTrue(change.after));
            }
        }
    }

    // KConfig's own notice, that the programs following a file wait for
    static const QRegularExpression notInPaths(u"[^A-Za-z0-9_]"_s);
    for (auto it = notices.cbegin(); it != notices.cend(); ++it) {
        signal(u'/' + QString(it.key()).replace(notInPaths, u"_"_s), u"org.kde.kconfig.notify"_s, u"ConfigChanged"_s, {QVariant::fromValue(it.value())});
    }

    if (fonts) {
        signal(u"/KDEPlatformTheme"_s, u"org.kde.KDEPlatformTheme"_s, u"refreshFonts"_s);
        globalSettings(1);
    }
    if (colours) {
        globalSettings(0);
    }
    if (style) {
        globalSettings(2);
    }
    if (icons) {
        for (int group = 0; group < 6; ++group) {
            signal(u"/KIconLoader"_s, u"org.kde.KIconLoader"_s, u"iconChanged"_s, {group});
        }
        globalSettings(4);
    }
    if (cursor) {
        globalSettings(5);
    }
    if (files.contains(u"kcminputrc"_s) || files.contains(u"kdeglobals"_s)) {
        globalSettings(3);
    }
    if (files.contains(u"breezengrc"_s)) {
        for (const auto &path : {u"/BreezeStyle"_s, u"/BreezeDecoration"_s}) {
            signal(path, u"org.kde.Breeze.Style"_s, u"reparseConfiguration"_s);
        }
    }
    if (files.contains(u"kxkbrc"_s)) {
        signal(u"/Layouts"_s, u"org.kde.keyboard"_s, u"reloadConfig"_s);
    }
    if (files.contains(u"kwinrc"_s) || files.contains(u"breezengrc"_s) || files.contains(u"kdeglobals"_s)) {
        signal(u"/KWin"_s, u"org.kde.KWin"_s, u"reloadConfig"_s);
        for (auto it = effects.cbegin(); it != effects.cend(); ++it) {
            call(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, it.value() ? u"loadEffect"_s : u"unloadEffect"_s, {it.key()});
        }
    }
    if (files.contains(u"kscreenlockerrc"_s)) {
        call(u"org.kde.screensaver"_s, u"/ScreenSaver"_s, u"org.kde.screensaver"_s, u"configure"_s);
    }
    if (files.contains(u"powerdevilrc"_s)) {
        static const QString power = u"org.kde.Solid.PowerManagement"_s;
        call(power, u"/org/kde/Solid/PowerManagement"_s, power, u"reparseConfiguration"_s);
        call(power, u"/org/kde/Solid/PowerManagement"_s, power, u"refreshStatus"_s);
    }
    return true;
}
}
