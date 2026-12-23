/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// The layouts the computer knows (xkeyboard-config's list), with names one can recognise: "Italiano", "Inglese (USA), con
// accenti". In languages other than Italian and English the names are xkeyboard-config's own, translated by it.
namespace NgLayouts
{
struct Layout {
    QString code; // "us"
    QString variant; // "intl"; empty: the plain one
    QString english; // as the list calls it
    QString translated; // the same, by its own catalogue (as KWin says it)
    QString name; // as we say it
    QString note; // what is different in it, if there is something to say
    QStringList countries; // two letters each
    QStringList languages; // three letters each
    bool rare = false;

    QString id() const
    {
        return idOf(code, variant);
    }
    static QString idOf(const QString &code, const QString &variant)
    {
        return variant.isEmpty() ? code : code + u'(' + variant + u')';
    }

    // what it is looked for by, without accents or capitals
    QStringList words;
};

// "language": of the names, "it", "en" or another (empty: the user's)
QList<Layout> readLayouts(const QString &language = QString());
// (read once)
const QList<Layout> &layouts();
const Layout *find(const QList<Layout> &all, const QString &code, const QString &variant);
// the one KWin calls "longName"; nullptr: none, or more than one
const Layout *named(const QList<Layout> &all, const QString &code, const QString &longName);
// the variant of "code" that KWin calls "longName"; "likely" if it is that one, or if the name tells nothing
QString variantOf(const QList<Layout> &all, const QString &code, const QString &longName, const QString &likely);

// best first; no text: the ones of "language" and "country" ("it", "IT"), then the commonest
QList<const Layout *> search(const QList<Layout> &all, const QString &text, const QString &language, const QString &country, int most = 40);

// (for the tests)
QString plainName(const QString &english, const QString &translated, bool italian);
QString fold(const QString &text);

// an option ("compose:ralt") as the list calls it, translated by its own catalogue; itself if it is not there
QString optionName(const QString &option);
}
