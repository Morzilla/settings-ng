/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "policy.h"

#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace NgHistory::Policy
{
QStringList files()
{
    static const QStringList list = [] {
        QStringList names{
            u"kdeglobals"_s,        u"kwinrc"_s,     u"kcminputrc"_s,   u"kxkbrc"_s,    u"plasmarc"_s,         u"kscreenlockerrc"_s,
            u"powerdevilrc"_s,      u"breezengrc"_s, u"ksplashrc"_s,    u"krunnerrc"_s, u"plasmanotifyrc"_s,   u"kglobalshortcutsrc"_s,
            u"plasma-localerc"_s,   u"klaunchrc"_s,  u"knighttimerc"_s, u"ksmserverrc"_s,   u"kaccessrc"_s,
        };
        for (const auto &name : {"kdeglobals"_L1, "kwinrc"_L1, "kcminputrc"_L1, "plasmarc"_L1, "ksplashrc"_L1, "kscreenlockerrc"_L1}) {
            names.append(ThemeFolder + name);
        }
        return names;
    }();
    return list;
}

QString baseName(const QString &file)
{
    return file.startsWith(ThemeFolder) ? file.mid(ThemeFolder.size()) : file;
}

Kind kindOf(const QString &file, const QString &group, const QString &key)
{
    const QString name = baseName(file);
    const QString first = group.section(GroupSeparator, 0, 0);

    // whatever the file: what a program remembers by itself, and anything that looks like a secret
    static const QRegularExpression noisyGroup(u"^(State|MainWindow|\\$Version|KFileDialog Settings|DirSelect Dialog|FileDialogSize|Recent.*|.*History.*|.*Dialog)$"_s,
                                               QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression noisyKey(
        u"^(State|Seen|_k_friendly_name|update_info|Last.*|Recent.*|(Width|Height|Window-Maximized|.*XPosition|.*YPosition|.*(Width|Height)) \\d.*|.*Screen-?\\d.*|"
        "\\d+ screens?:.*|.*(history|timestamp|geometry).*|.*(password|passwd|passphrase|secret|token|cookie|credential).*)$"_s,
        QRegularExpression::CaseInsensitiveOption);
    // (settings whose names only sound like it: whether a password is asked, whether a history is kept)
    static const QStringList settings{u"RequirePassword"_s, u"historyBehavior"_s, u"ShowInHistory"_s, u"LowPriorityHistory"_s};
    if (noisyGroup.match(first).hasMatch() || key.isEmpty() || (noisyKey.match(key).hasMatch() && !settings.contains(key))) {
        return Noise;
    }

    if (name == "kwinrc"_L1) {
        // the tiles' layout and the desktops are KWin's own state: it would write its own over what is put back
        if (first == "Tiling"_L1 || first == "Desktops"_L1 || first == "Xwayland"_L1 || first == "SubSession"_L1 || first.startsWith("Script-"_L1)
            || key.startsWith("Latitude"_L1) || key.startsWith("Longitude"_L1)) {
            return Noise;
        }
        // (how large the zoom is, which KWin writes at every press of its keys and starts from the next time)
        if (first == "Effect-zoom"_L1 && key == "InitialZoom"_L1) {
            return Noise;
        }
        if (isTrialNote(name, group, key)) {
            return Companion;
        }
    } else if (name == "knighttimerc"_L1) {
        // (where the user is)
        if (key == "Latitude"_L1 || key == "Longitude"_L1) {
            return Noise;
        }
    } else if (name == "plasmarc"_L1) {
        if (first == "Wallpapers"_L1) {
            return Noise;
        }
    } else if (name == "kdeglobals"_L1) {
        if (key == "ColorSchemeHash"_L1) {
            return Companion;
        }
    } else if (name == "kaccessrc"_L1) {
        // (a note of the page "Accessibility": see pages/access/settings.cpp)
        if (key == "NgSilenced"_L1) {
            return Companion;
        }
    } else if (name == "kglobalshortcutsrc"_L1) {
        if (group.contains("$InverseAction"_L1) || key.startsWith("switch-to-activity-"_L1)) {
            return Noise;
        }
    } else if (name == "breezengrc"_L1) {
        // (notes the theme takes for itself)
        if (key == "FloatingPanelApplied"_L1) {
            return Noise;
        }
    }
    return Setting;
}

bool isTrialNote(const QString &file, const QString &group, const QString &key)
{
    return file == "kwinrc"_L1 && group == "NgAccess"_L1 && key == "OnTrial"_L1;
}

namespace
{
// (a program's own shortcuts, in [services], have the active keys alone)
bool isShortcut(const QString &file, const QString &group)
{
    return file == "kglobalshortcutsrc"_L1 && !group.startsWith("services"_L1);
}
}

bool isSame(const QString &file, const QString &group, const Value &one, const Value &other)
{
    if (one == other) {
        return true;
    }
    if (!isShortcut(file, group)) {
        return false;
    }
    const auto activeOf = [](const Value &value, const Value &fallback) {
        // (not there: the default ones)
        return value.present ? splitList(value.raw).value(0) : splitList(fallback.raw).value(1);
    };
    return activeOf(one, other) == activeOf(other, one);
}

Value toPutBack(const QString &file, const QString &group, const Value &before, const Value &now)
{
    if (before.present || !now.present || !isShortcut(file, group)) {
        return before;
    }
    Value value = now;
    QStringList parts = splitList(now.raw);
    if (parts.size() >= 2) {
        parts[0] = parts.at(1);
        value.raw = joinList(parts);
    }
    return value;
}
}
