/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "layouts.h"

#include "keymap.h"

#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <memory>

#include <libintl.h>
#include <xkbcommon/xkbregistry.h>

using namespace Qt::StringLiterals;

namespace
{
QString fromCatalogue(const char *domain, const QString &text)
{
    if (text.isEmpty()) {
        return text;
    }
    return QString::fromUtf8(dgettext(domain, text.toUtf8().constData()));
}

// (its catalogue has these two as in the XML)
QString translatedByXkb(const QString &text)
{
    QString key = text;
    key.replace(u'<', "&lt;"_L1).replace(u'>', "&gt;"_L1);
    return fromCatalogue("xkeyboard-config", key).replace("&lt;"_L1, "<"_L1).replace("&gt;"_L1, ">"_L1);
}

void openCatalogues()
{
    static const bool done = [] {
        for (const char *domain : {"xkeyboard-config", "iso_639-3", "iso_3166-1"}) {
            bind_textdomain_codeset(domain, "UTF-8");
        }
        return true;
    }();
    Q_UNUSED(done)
}

QString countryName(const QString &code, bool translated)
{
    const QLocale::Territory territory = QLocale::codeToTerritory(code);
    if (territory == QLocale::AnyTerritory) {
        return QString();
    }
    const QString english = QLocale::territoryToString(territory);
    return translated ? fromCatalogue("iso_3166-1", english) : english;
}

bool isCountry(const QString &name)
{
    static const QSet<QString> all = [] {
        QSet<QString> all;
        for (int one = QLocale::AnyTerritory + 1; one <= QLocale::LastTerritory; ++one) {
            all.insert(QLocale::territoryToString(QLocale::Territory(one)));
        }
        return all;
    }();
    return all.contains(name);
}

struct Plain {
    const char *said;
    const char *en;
    const char *it;
};

// what the list adds to a name, in words for who does not know keyboards
constexpr Plain Parts[] = {
    {"US", "US", "USA"},
    {"UK", "UK", "Regno Unito"},
    {"intl.", "international", "internazionale"},
    {"alt. intl.", "international, the other one", "internazionale, l'altra"},
    {"with dead keys", "with accents", "con accenti"},
    {"with AltGr dead keys", "accents with AltGr", "accenti con AltGr"},
    {"no dead keys", "accent signs at once", "segni degli accenti subito"},
    {"dead tilde", "tilde that waits for a letter", "tilde che aspetta la lettera"},
    {"dead acute", "acute that waits for a letter", "accento acuto che aspetta la lettera"},
    {"dead grave acute", "accents that wait for a letter", "accenti che aspettano la lettera"},
    {"Macintosh", "Apple keyboard", "tastiera Apple"},
    {"Windows", "as on Windows", "come su Windows"},
    {"legacy", "old one", "vecchia"},
    {"alt.", "alternative", "alternativa"},
    {"phonetic", "by sound", "secondo il suono"},
    {"typewriter", "typewriter", "macchina da scrivere"},
    {"Latin", "Latin letters", "lettere latine"},
    {"Cyrillic", "Cyrillic letters", "lettere cirilliche"},
    {"extended", "extended", "estesa"},
    {"euro on 5", "euro on the 5", "euro sul 5"},
    {"programmer Dvorak", "Dvorak for programmers", "Dvorak per programmatori"},
    {"classic Dvorak", "old Dvorak", "vecchia Dvorak"},
    {"Dvorak, one-handed, left", "Dvorak for the left hand alone", "Dvorak per la sola mano sinistra"},
    {"Dvorak, one-handed, right", "Dvorak for the right hand alone", "Dvorak per la sola mano destra"},
    {"Kana", "kana letters", "lettere kana"},
    {"Latin American", "Latin America", "America Latina"},
};

// (the languages' catalogue does not have these, or has them otherwise)
constexpr Plain Languages[] = {
    {"Greek", "Greek", "Greco"},       {"Belgian", "Belgian", "Belga"},          {"Indian", "Indian", "Indiano"},
    {"Moldavian", "Moldavian", "Moldavo"}, {"Kyrgyz", "Kyrgyz", "Kirghiso"},     {"Tajik", "Tajik", "Tagico"},
    {"Montenegrin", "Montenegrin", "Montenegrino"}, {"Taiwanese", "Taiwanese", "Taiwanese"}, {"Burmese", "Burmese", "Birmano"},
    {"Uzbek", "Uzbek", "Uzbeco"},      {"Turkmen", "Turkmen", "Turkmeno"},       {"Nepali", "Nepali", "Nepalese"},
    {"EurKEY", "EurKEY", "EurKEY"},
};

// (options chosen elsewhere that may be met, in the words of the page's own choices)
constexpr Plain Options[] = {
    {"grp:toggle", "Right Alt", "Alt destro"},
    {"grp:lalt_toggle", "Left Alt", "Alt sinistro"},
    {"grp:lctrl_lshift_toggle", "Left Ctrl + left Shift", "Ctrl + Maiusc di sinistra"},
    {"grp:rctrl_rshift_toggle", "Right Ctrl + right Shift", "Ctrl + Maiusc di destra"},
    {"grp:lalt_lshift_toggle", "Left Alt + left Shift", "Alt + Maiusc di sinistra"},
    {"grp:ctrl_alt_toggle", "Ctrl + Alt", "Ctrl + Alt"},
    {"grp:shifts_toggle", "Both Shift keys", "I due Maiusc insieme"},
    {"grp:shift_caps_toggle", "Shift + Caps Lock", "Maiusc + Bloc Maiusc"},
    {"grp:menu_toggle", "Menu", "Menu"},
    {"grp:lwin_toggle", "Left Meta", "Meta sinistro"},
    {"grp:rwin_toggle", "Right Meta", "Meta destro"},
    {"compose:lwin", "Left Meta", "Meta sinistro"},
    {"compose:rwin", "Right Meta", "Meta destro"},
    {"compose:lctrl", "Left Ctrl", "Ctrl sinistro"},
    {"compose:prsc", "Print Screen", "Stamp"},
    {"compose:ins", "Insert", "Ins"},
    {"compose:paus", "Pause", "Pausa"},
    {"compose:sclk", "Scroll Lock", "Bloc Scorr"},
    {"compose:102", "The key < >", "Il tasto < >"},
    {"caps:swapescape", "Esc, the two swapped", "Esc, scambiati"},
    {"ctrl:swapcaps", "Ctrl, the two swapped", "Ctrl, scambiati"},
    {"caps:super", "Meta", "Meta"},
    {"caps:backspace", "Backspace", "Backspace"},
    {"caps:numlock", "Num Lock", "Bloc Num"},
};

QString noteOf(const NgLayouts::Layout &layout, bool italian)
{
    const auto say = [italian](const char *en, const char *it) {
        return QString::fromUtf8(italian ? it : en);
    };
    if (layout.variant.isEmpty() && QStringList{u"cn"_s, u"tw"_s, u"jp"_s, u"kr"_s}.contains(layout.code)) {
        return say("Writes Latin letters: for the others you need an input method too, such as Fcitx", "Scrive lettere latine: per le altre serve anche un metodo di inserimento, per esempio Fcitx");
    }
    const QString &name = layout.english;
    if (name.contains("AltGr dead keys"_L1)) {
        return say("Accents with the right Alt; the other keys write as usual", "Gli accenti con Alt destro; gli altri tasti scrivono come sempre");
    }
    if (name.contains("no dead keys"_L1)) {
        return say("The accent signs do not wait for a letter", "I segni degli accenti non aspettano una lettera");
    }
    if (name.contains("with dead keys"_L1)) {
        return say("To write “é” press the key ' and then E. For ' alone, press the space bar after it", "Per scrivere «é» premi il tasto ' e poi E. Per il solo ' premi dopo la barra spaziatrice");
    }
    if (name.contains("Macintosh"_L1)) {
        return say("For the keyboard of an Apple computer", "Per la tastiera di un computer Apple");
    }
    for (const auto other : {"Dvorak"_L1, "Colemak"_L1, "Workman"_L1, "Norman"_L1, "BEPO"_L1, "Neo 2"_L1, "Ergo"_L1, "Nativo"_L1, "Halmak"_L1}) {
        if (name.contains(other)) {
            return say("The letters are in another order", "Le lettere sono in un altro ordine");
        }
    }
    if (name.contains("phonetic"_L1)) {
        return say("Each letter where its sound is on a Latin keyboard", "Ogni lettera dove sta il suo suono su una tastiera latina");
    }
    if (name.contains("legacy"_L1) || name.contains("typewriter"_L1) || name.contains("DOS"_L1)) {
        return say("An older arrangement of the keys", "Una disposizione più vecchia dei tasti");
    }
    if (name.endsWith("(US)"_L1) && layout.code != "us"_L1) {
        return say("The keys are where an American keyboard has them", "I tasti sono dove li ha una tastiera americana");
    }
    return QString();
}

QStringList partsOf(const QString &description, QString *base)
{
    const qsizetype open = description.indexOf(" ("_L1);
    *base = open < 0 ? description : description.left(open);
    if (open < 0) {
        return {};
    }
    QString inside = description.mid(open + 2);
    if (inside.endsWith(u')')) {
        inside.chop(1);
    }
    return inside.split(", "_L1);
}
}

namespace NgLayouts
{
QString fold(const QString &text)
{
    const QString apart = text.normalized(QString::NormalizationForm_KD);
    QString plain;
    plain.reserve(apart.size());
    for (const QChar letter : apart) {
        if (letter.category() != QChar::Mark_NonSpacing) {
            plain.append(letter);
        }
    }
    return plain.toCaseFolded().trimmed();
}

QString plainName(const QString &english, const QString &translated, bool italian)
{
    QString base;
    QString translatedBase;
    QStringList parts = partsOf(english, &base);
    const QStringList translatedParts = partsOf(translated, &translatedBase);
    const auto known = [italian](const Plain &one) {
        return QString::fromUtf8(italian ? one.it : one.en);
    };

    const auto language = std::find_if(std::begin(Languages), std::end(Languages), [&base](const Plain &one) {
        return base == QLatin1String(one.said);
    });
    QString name = base;
    if (language != std::end(Languages)) {
        name = known(*language);
    } else if (italian) {
        // ("Italiano" and not "Italiana", as the keyboard's catalogue has it: here it is a language)
        name = fromCatalogue("iso_639-3", base).section(u';', 0, 0).trimmed();
        name = name == base || name.isEmpty() ? translatedBase : name;
    }
    if (!name.isEmpty()) {
        name[0] = name[0].toUpper();
    }

    QString country;
    QStringList rest;
    // ("one-handed" goes with what is before it)
    const QString whole = parts.join(", "_L1);
    const auto phrase = std::find_if(std::begin(Parts), std::end(Parts), [&whole](const Plain &one) {
        return whole == QLatin1String(one.said);
    });
    if (phrase != std::end(Parts) && parts.size() > 1) {
        return name + u", "_s + known(*phrase);
    }
    for (qsizetype i = 0; i < parts.size(); ++i) {
        const QString &part = parts[i];
        const auto plain = std::find_if(std::begin(Parts), std::end(Parts), [&part](const Plain &one) {
            return part == QLatin1String(one.said);
        });
        QString said = plain != std::end(Parts) ? known(*plain)
            : !italian                          ? part
            : isCountry(part)                   ? fromCatalogue("iso_3166-1", part)
            : translatedParts.size() == parts.size() ? translatedParts[i]
                                                     : part;
        if (i == 0 && (part == "US"_L1 || part == "UK"_L1 || part == "Latin American"_L1 || isCountry(part))) {
            country = said;
        } else if (!(part == "intl."_L1 && i + 1 < parts.size() && parts[i + 1].contains("dead keys"_L1))) {
            // (with the accents told next, "international" tells nothing)
            rest.append(said);
        }
    }
    if (!country.isEmpty()) {
        name += u" ("_s + country + u')';
    }
    return rest.isEmpty() ? name : name + u", "_s + rest.join(u", "_s);
}

QList<Layout> readLayouts(const QString &wanted)
{
    openCatalogues();
    const QString language = wanted.isEmpty() ? QLocale::languageToCode(QLocale().language()) : wanted;
    const bool italian = language == "it"_L1;
    const bool ours = italian || language == "en"_L1;

    QList<Layout> all;
    const std::unique_ptr<rxkb_context, decltype(&rxkb_context_unref)> context(
        rxkb_context_new(rxkb_context_flags(RXKB_CONTEXT_LOAD_EXOTIC_RULES)), &rxkb_context_unref);
    if (!context) {
        return all;
    }
    rxkb_context_set_log_level(context.get(), RXKB_LOG_LEVEL_CRITICAL);
    if (!rxkb_context_parse_default_ruleset(context.get())) {
        return all;
    }
    for (rxkb_layout *one = rxkb_layout_first(context.get()); one; one = rxkb_layout_next(one)) {
        Layout layout;
        layout.code = QString::fromUtf8(rxkb_layout_get_name(one));
        layout.variant = QString::fromUtf8(rxkb_layout_get_variant(one));
        if (layout.code.isEmpty() || layout.code == "custom"_L1) {
            continue; // (a place for a layout of one's own, that is empty)
        }
        layout.english = QString::fromUtf8(rxkb_layout_get_description(one));
        layout.rare = rxkb_layout_get_popularity(one) == RXKB_POPULARITY_EXOTIC;
        for (rxkb_iso639_code *code = rxkb_layout_get_iso639_first(one); code; code = rxkb_iso639_code_next(code)) {
            layout.languages.append(QString::fromUtf8(rxkb_iso639_code_get_code(code)));
        }
        for (rxkb_iso3166_code *code = rxkb_layout_get_iso3166_first(one); code; code = rxkb_iso3166_code_next(code)) {
            layout.countries.append(QString::fromUtf8(rxkb_iso3166_code_get_code(code)));
        }
        layout.translated = translatedByXkb(layout.english);
        layout.name = ours ? plainName(layout.english, layout.translated, italian) : layout.translated;
        if (layout.name.isEmpty()) {
            layout.name = layout.id();
        }
        layout.note = noteOf(layout, italian);
        all.append(layout);
    }

    // two with one name could not be told apart
    QHash<QString, int> times;
    for (const Layout &layout : std::as_const(all)) {
        ++times[layout.name];
    }
    for (Layout &layout : all) {
        if (times.value(layout.name) > 1) {
            layout.name = (layout.translated.isEmpty() ? layout.name : layout.translated) + u" ["_s + layout.id() + u']';
        }
    }

    for (Layout &layout : all) {
        // (how one may say it: by its language, also as it calls itself, by the country, by its letters)
        QStringList said{layout.name, layout.english, layout.translated, layout.code, layout.variant, layout.id()};
        for (const QString &code : std::as_const(layout.countries)) {
            said << countryName(code, false) << countryName(code, true);
        }
        for (const QString &code : std::as_const(layout.languages)) {
            if (const QLocale::Language spoken = QLocale::codeToLanguage(code); spoken != QLocale::AnyLanguage && spoken != QLocale::C) {
                const QString english = QLocale::languageToString(spoken);
                said << english << fromCatalogue("iso_639-3", english);
                const QLocale native(spoken);
                if (native.language() == spoken) {
                    said << native.nativeLanguageName();
                }
            }
        }
        if (layout.code == "us"_L1) {
            said << u"america american americano americana"_s;
        } else if (layout.code == "gb"_L1) {
            said << u"britain british england britannico britannica inghilterra"_s;
        }
        QStringList words;
        for (const QString &one : std::as_const(said)) {
            if (const QString folded = fold(one); !folded.isEmpty() && !words.contains(folded)) {
                words.append(folded);
            }
        }
        layout.words = words;
    }
    return all;
}

const QList<Layout> &layouts()
{
    static const QList<Layout> all = readLayouts();
    return all;
}

const Layout *find(const QList<Layout> &all, const QString &code, const QString &variant)
{
    const auto found = std::find_if(all.cbegin(), all.cend(), [&](const Layout &layout) {
        return layout.code == code && layout.variant == variant;
    });
    return found == all.cend() ? nullptr : &*found;
}

const Layout *named(const QList<Layout> &all, const QString &code, const QString &longName)
{
    const Layout *found = nullptr;
    for (const Layout &layout : all) {
        if (layout.code == code && !longName.isEmpty() && (layout.translated == longName || layout.english == longName)) {
            if (found) {
                return nullptr;
            }
            found = &layout;
        }
    }
    return found;
}

QString variantOf(const QList<Layout> &all, const QString &code, const QString &longName, const QString &likely)
{
    openCatalogues();
    // (KWin says the name inside the keymap: some layouts have another in the list)
    const auto called = [&code, &longName](const QString &variant) {
        const QString inside = NgKeymap::nameOf(code, variant);
        return !inside.isEmpty() && (inside == longName || translatedByXkb(inside) == longName);
    };
    if (longName.isEmpty() || called(likely)) {
        return likely;
    }
    QStringList variants;
    for (const Layout &one : all) {
        if (one.code == code && called(one.variant)) {
            variants.append(one.variant);
        }
    }
    if (variants.size() != 1) {
        if (const Layout *layout = named(all, code, longName)) {
            return layout->variant;
        }
    }
    return variants.value(0, likely);
}

QList<const Layout *> search(const QList<Layout> &all, const QString &text, const QString &language, const QString &country, int most)
{
    QList<std::pair<int, const Layout *>> ranked;
    const QString wanted = fold(text);
    if (wanted.isEmpty()) {
        const QStringList common{u"us"_s, u"us(intl)"_s, u"gb"_s, u"fr"_s, u"de"_s, u"es"_s};
        for (const Layout &layout : all) {
            int rank = -1;
            // (three letters there, two in the locale)
            const bool spoken = std::any_of(layout.languages.cbegin(), layout.languages.cend(), [&](const QString &code) {
                return QLocale::languageToCode(QLocale::codeToLanguage(code)) == language;
            });
            const bool here = layout.countries.contains(country);
            if (layout.variant.isEmpty() && spoken && here) {
                rank = 0;
            } else if (layout.variant.isEmpty() && here) {
                rank = 1;
            } else if (const qsizetype place = common.indexOf(layout.id()); place >= 0) {
                rank = 2 + int(place);
            }
            if (rank >= 0) {
                ranked.append({rank, &layout});
            }
        }
    } else {
        const QStringList tokens = wanted.split(u' ', Qt::SkipEmptyParts);
        for (const Layout &layout : all) {
            // every word of it is somewhere, at the beginning of a word
            int worst = 0;
            for (const QString &token : tokens) {
                int best = 100;
                for (qsizetype i = 0; i < layout.words.size() && best > 0; ++i) {
                    const QString &word = layout.words[i];
                    if (word == token) {
                        best = 0;
                    } else if (word.startsWith(token)) {
                        best = qMin(best, i < 3 ? 1 : 4);
                    } else {
                        for (qsizetype at = word.indexOf(token); at > 0; at = word.indexOf(token, at + 1)) {
                            if (!word[at - 1].isLetterOrNumber()) {
                                // ("English (US)": the country itself, before what is only said after it)
                                best = qMin(best, i >= 3 ? 5 : word[at - 1] == u'(' ? 2 : 3);
                                break;
                            }
                        }
                    }
                }
                worst = qMax(worst, best);
            }
            if (worst < 100) {
                const bool spoken = layout.countries.contains(country);
                // (of two for one language, first the one that is for that alone)
                const int others = qMin(2, int(qMax<qsizetype>(1, layout.languages.size())) - 1);
                ranked.append({worst * 16 + (layout.variant.isEmpty() ? 0 : 10) + (layout.rare ? 80 : 0) + others * 2 - (spoken ? 1 : 0), &layout});
            }
        }
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto &one, const auto &other) {
        return one.first < other.first;
    });
    QList<const Layout *> found;
    for (const auto &[rank, layout] : std::as_const(ranked)) {
        if (found.size() == most) {
            break;
        }
        found.append(layout);
    }
    return found;
}

QString optionName(const QString &option)
{
    static const QHash<QString, QString> names = [] {
        openCatalogues();
        const bool italian = QLocale().language() == QLocale::Italian;
        const bool ours = italian || QLocale().language() == QLocale::English;
        static const QRegularExpression win(u"\\bWin\\b"_s);
        static const QRegularExpression plus(u"(?<=\\S)\\+(?=\\S)"_s);
        QHash<QString, QString> names;
        const std::unique_ptr<rxkb_context, decltype(&rxkb_context_unref)> context(
            rxkb_context_new(rxkb_context_flags(RXKB_CONTEXT_LOAD_EXOTIC_RULES)), &rxkb_context_unref);
        if (!context) {
            return names;
        }
        rxkb_context_set_log_level(context.get(), RXKB_LOG_LEVEL_CRITICAL);
        if (!rxkb_context_parse_default_ruleset(context.get())) {
            return names;
        }
        for (rxkb_option_group *group = rxkb_option_group_first(context.get()); group; group = rxkb_option_group_next(group)) {
            for (rxkb_option *one = rxkb_option_first(group); one; one = rxkb_option_next(one)) {
                const QString id = QString::fromUtf8(rxkb_option_get_name(one));
                const auto plain = std::find_if(std::begin(Options), std::end(Options), [&id](const Plain &one) {
                    return id == QLatin1String(one.said);
                });
                if (ours && plain != std::end(Options)) {
                    names.insert(id, QString::fromUtf8(italian ? plain->it : plain->en));
                } else {
                    // (the caps as the rest of the page writes them)
                    QString name = translatedByXkb(QString::fromUtf8(rxkb_option_get_description(one)));
                    name.replace(win, u"Meta"_s).replace(plus, u" + "_s);
                    names.insert(id, name);
                }
            }
        }
        return names;
    }();
    return names.value(option, option);
}
}
