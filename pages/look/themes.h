/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

class QObject;

// The global themes installed here (KDE's Plasma/LookAndFeel packages), what each one sets, and the light and the dark
// one of the quick choice. Used by the page "Look" and by the home.
namespace NgThemes
{
struct Theme {
    QString id;
    QString name;
    QString preview; // the picture of its own, a file; empty: none
    // what it sets: "colours", "style", "icons", "pointer", "frames", "panel", "fonts", "start", "wallpaper"; by it, the
    // name of what is set. Empty: a broken package, that would change nothing
    QMap<QString, QString> parts;
    bool layout = false; // it brings its own arrangement of the panels
    bool dark = false; // its colours are dark

    bool isValid() const
    {
        return !id.isEmpty();
    }
    bool isWhole() const
    {
        return !parts.isEmpty();
    }
};

QList<Theme> installed();
Theme theme(const QString &id);

// the file of a colour scheme; empty when it is not installed
QString schemeFile(const QString &scheme);
// the colours a scheme draws with: "window", "view", "button", "text", "accent", "title"; empty without the file
QVariantMap coloursOf(const QString &scheme);
bool isDark(const QVariantMap &colours);

// of a wallpaper that is a folder with one picture for each size: one large enough for a page, no more
QString pictureIn(const QString &folder, bool dark);

// how things are now, whoever set them: the names of the parts, as in Theme::parts
QMap<QString, QString> current();
QString currentTheme();
bool automatic();

// The two themes of the quick choice. The one in use is one of them; the other is its sister, if it has one, else the
// one set for the automatic change, else Breeze NG Aurora's or Breeze's. With the automatic change on: the two set for it.
struct Pair {
    QString light;
    QString dark;
};
Pair pair(const QList<Theme> &themes);

// "light", "dark" or "auto"
QString mode();
// done: whether it went well; called once the theme is applied (for "auto", as soon as it is on: Plasma does the rest)
void setMode(const QString &mode, QObject *parent, const std::function<void(bool)> &done);
void apply(const QString &id, bool layout, QObject *parent, const std::function<void(bool)> &done);
// One of Plasma's tools, given up after a while. It goes on without the parent, which then is not told: a theme applied
// half way would be worse than one applied unseen; the program waits for it before it ends
void run(const QString &program, const QStringList &arguments, QObject *parent, const std::function<void(bool)> &done);
// whether one of them is at work, started here or by another page of the program
bool isWorking();

// The parts the user has chosen on their own: the theme in use sets another one (but the colours, which light and dark
// change by their nature). And of those, the ones that are no longer the same.
QMap<QString, QString> ownParts();
QStringList replaced(const QMap<QString, QString> &own);
}
