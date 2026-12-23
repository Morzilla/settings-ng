/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KService>

#include <QList>
#include <QString>
#include <QStringList>

// What one uses an app for, the types of file (or of address) that belong to it, and the apps that can do it.
namespace Uses
{
struct Type {
    QString name; // as the database of types calls it, never one of its other names
    QString label; // for people: "WebP"
    bool rare = false; // written like the others, but few have ever heard of it: not named
};

struct Use {
    QString id;
    // the first one says which app is "the" one; empty for the terminal, which opens no file
    QList<Type> types;
    // types that go with the use only if they went with its app until now
    QList<Type> followers;
    // the categories of the apps made for it; the others that can do it are kept apart
    QStringList categories;
    QStringList notCategories;
    // what to look for in the software centre: a type of file or, for what is not one, words
    QString mime;
    QString words;
};
const QList<Use> &all();
const Use *find(const QString &id);

// A program as one sees it: some install a hidden launcher more for each kind of file (Okular), or a second one of the
// same (Brave). They are one app, and each type is written with the launcher that declares it.
struct App {
    KService::Ptr shown;
    QList<KService::Ptr> faces; // "shown" first
    bool hidden = false; // no launcher of it is meant to be seen

    QString id() const;
    bool has(const KService::Ptr &service) const;
    // the launcher that opens the type; null: it cannot
    KService::Ptr faceFor(const QString &type) const;
};
// from every launcher there is
QList<App> apps(const KService::List &services);

// as KDE's page tells: the type itself or one it is a kind of
bool supports(const KService::Ptr &service, const QString &type);
// the name of a type in the database ("audio/x-flac" is "audio/flac"); empty: there is no such type
QString canonical(const QString &type);
bool madeFor(const App &app, const Use &use);
// the program a launcher starts, without its folder; for Flatpak the app
QString program(const KService::Ptr &service);
// "flatpak", "snap", "user" (put there by the user) or ""
QString origin(const KService::Ptr &service);
// "org.kde.kate.desktop", which is not there any more: "kate"
QString nameOfGone(const QString &id);
}
