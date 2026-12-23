/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "keymap.h"

#include <QHash>
#include <QSet>

#include <algorithm>
#include <memory>

#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

using namespace Qt::StringLiterals;

namespace
{
struct Free {
    void operator()(xkb_context *it) const
    {
        xkb_context_unref(it);
    }
    void operator()(xkb_keymap *it) const
    {
        xkb_keymap_unref(it);
    }
    void operator()(xkb_state *it) const
    {
        xkb_state_unref(it);
    }
};
using Keymap = std::unique_ptr<xkb_keymap, Free>;

Keymap make(const QString &layout, const QString &variant, const QStringList &options = {})
{
    // (the program's environment is not to have a say, only what is asked)
    static const std::unique_ptr<xkb_context, Free> context(xkb_context_new(XKB_CONTEXT_NO_ENVIRONMENT_NAMES));
    if (!context || layout.isEmpty()) {
        return nullptr;
    }
    xkb_context_set_log_level(context.get(), XKB_LOG_LEVEL_CRITICAL);
    // (a layout that does not exist is an error that is looked for here, and nothing for the log)
    xkb_context_set_log_fn(context.get(), [](xkb_context *, xkb_log_level, const char *, va_list) {
    });
    const QByteArray name = layout.toLatin1();
    const QByteArray kind = variant.toLatin1();
    const QByteArray with = options.join(u',').toLatin1();
    const xkb_rule_names names = {.rules = nullptr, .model = "pc105", .layout = name.constData(), .variant = kind.constData(), .options = with.constData()};
    return Keymap(xkb_keymap_new_from_names(context.get(), &names, XKB_KEYMAP_COMPILE_NO_FLAGS));
}

NgKeymap::Sign signOf(xkb_keysym_t symbol)
{
    // the accents that wait for a letter write nothing by themselves
    static const QHash<xkb_keysym_t, QString> waiting{
        {XKB_KEY_dead_grave, u"`"_s},        {XKB_KEY_dead_acute, u"´"_s},     {XKB_KEY_dead_circumflex, u"^"_s}, {XKB_KEY_dead_tilde, u"~"_s},
        {XKB_KEY_dead_macron, u"¯"_s},       {XKB_KEY_dead_breve, u"˘"_s},     {XKB_KEY_dead_abovedot, u"˙"_s},   {XKB_KEY_dead_diaeresis, u"¨"_s},
        {XKB_KEY_dead_abovering, u"˚"_s},    {XKB_KEY_dead_doubleacute, u"˝"_s}, {XKB_KEY_dead_caron, u"ˇ"_s},    {XKB_KEY_dead_cedilla, u"¸"_s},
        {XKB_KEY_dead_ogonek, u"˛"_s},       {XKB_KEY_dead_iota, u"ͺ"_s},      {XKB_KEY_dead_belowdot, u"◌̣"_s},   {XKB_KEY_dead_hook, u"◌̉"_s},
        {XKB_KEY_dead_horn, u"◌̛"_s},         {XKB_KEY_dead_stroke, u"/"_s},    {XKB_KEY_dead_abovecomma, u"◌̓"_s}, {XKB_KEY_dead_abovereversedcomma, u"◌̔"_s},
        {XKB_KEY_dead_doublegrave, u"◌̏"_s},  {XKB_KEY_dead_belowring, u"◌̥"_s}, {XKB_KEY_dead_belowmacron, u"◌̱"_s}, {XKB_KEY_dead_belowcomma, u"◌̦"_s},
        {XKB_KEY_dead_currency, u"¤"_s},     {XKB_KEY_dead_greek, u"µ"_s},
    };
    if (const auto one = waiting.constFind(symbol); one != waiting.constEnd()) {
        return {*one, true};
    }
    char letters[16] = {};
    if (xkb_keysym_to_utf8(symbol, letters, sizeof(letters)) < 2) {
        return {};
    }
    QString text = QString::fromUtf8(letters);
    const char32_t first = text.toUcs4().value(0);
    if (first < 0x20 || first == 0x7f || QChar::isSpace(first) || QChar::category(first) == QChar::Other_Format || QChar::category(first) == QChar::Other_Control) {
        return {}; // (nothing to draw)
    }
    if (QChar::category(first) == QChar::Other_PrivateUse) {
        return {}; // (no typeface has it)
    }
    if (const auto kind = QChar::category(first); kind == QChar::Mark_NonSpacing || kind == QChar::Mark_SpacingCombining || kind == QChar::Mark_Enclosing) {
        text.prepend(u'◌');
    }
    return {text, false};
}

QString lettersOf(xkb_keymap *map, xkb_keycode_t key, xkb_level_index_t level, bool *waits)
{
    const xkb_keysym_t *symbols = nullptr;
    const int count = xkb_keymap_key_get_syms_by_level(map, key, 0, level, &symbols);
    QString text;
    for (int i = 0; i < count; ++i) {
        const NgKeymap::Sign sign = signOf(symbols[i]);
        text += sign.text;
        *waits = *waits || sign.waits;
    }
    return text;
}

// the level that some modifiers held together lead to, whatever the kind of key (for a key of two levels, the third is not
// there: it writes as without)
NgKeymap::Sign signWith(xkb_keymap *map, xkb_state *state, xkb_keycode_t key, xkb_mod_mask_t mods)
{
    xkb_state_update_mask(state, mods, 0, 0, 0, 0, 0);
    if (xkb_keymap_num_layouts_for_key(map, key) == 0) {
        return {};
    }
    NgKeymap::Sign sign;
    sign.text = lettersOf(map, key, xkb_state_key_get_level(state, key, 0), &sign.waits);
    return sign;
}

xkb_mod_mask_t maskOf(xkb_keymap *map, const char *name)
{
    return xkb_keymap_mod_get_mask(map, name);
}

// a key that, pressed, leads to the third level
bool hasAltGr(xkb_keymap *map)
{
    bool found = false;
    struct Search {
        bool *found;
    } search{&found};
    xkb_keymap_key_for_each(
        map,
        [](xkb_keymap *map, xkb_keycode_t key, void *data) {
            if (xkb_keymap_num_layouts_for_key(map, key) == 0) {
                return;
            }
            // (the keycodes above are for keys that no keyboard has: "LVL3" is always among them)
            const char *name = xkb_keymap_key_get_name(map, key);
            if (!name || qstrcmp(name, "LVL3") == 0) {
                return;
            }
            const xkb_keysym_t *symbols = nullptr;
            const int count = xkb_keymap_key_get_syms_by_level(map, key, 0, 0, &symbols);
            for (int i = 0; i < count; ++i) {
                if (symbols[i] == XKB_KEY_ISO_Level3_Shift || symbols[i] == XKB_KEY_ISO_Level3_Latch || symbols[i] == XKB_KEY_ISO_Level3_Lock
                    || symbols[i] == XKB_KEY_Mode_switch) {
                    *static_cast<Search *>(data)->found = true;
                }
            }
        },
        &search);
    return found;
}

// American keyboards have a key less, and that of the backslash is elsewhere
bool isAmerican(const QString &layout)
{
    static const QSet<QString> all{u"us"_s, u"kr"_s, u"cn"_s, u"tw"_s, u"th"_s, u"ph"_s, u"in"_s, u"vn"_s, u"id"_s, u"my"_s, u"au"_s, u"nz"_s, u"bd"_s, u"pk"_s, u"lk"_s, u"np"_s, u"mm"_s, u"kh"_s, u"la"_s};
    return all.contains(layout);
}
}

namespace NgKeymap
{
QList<QList<Key>> keysOf(const QString &layout, const QString &variant, const QStringList &options)
{
    const Keymap map = make(layout, variant, options);
    if (!map) {
        return {};
    }
    const std::unique_ptr<xkb_state, Free> state(xkb_state_new(map.get()));
    if (!state) {
        return {};
    }
    const xkb_mod_mask_t shift = maskOf(map.get(), XKB_MOD_NAME_SHIFT);
    const xkb_mod_mask_t third = hasAltGr(map.get()) ? maskOf(map.get(), "LevelThree") : 0;

    const auto row = [](const char *prefix, int count) {
        QList<QByteArray> names;
        for (int i = 1; i <= count; ++i) {
            names.append(prefix + QByteArray::number(i).rightJustified(2, '0'));
        }
        return names;
    };
    QList<QByteArray> digits = row("AE", 12);
    digits.prepend("TLDE");
    QList<QByteArray> top = row("AD", 12);
    QList<QByteArray> middle = row("AC", 11);
    QList<QByteArray> bottom = row("AB", 10);
    if (isAmerican(layout)) {
        top.append("BKSL");
    } else {
        middle.append("BKSL");
        bottom.prepend("LSGT");
    }

    QList<QList<Key>> rows;
    for (const QList<QByteArray> &names : {digits, top, middle, bottom}) {
        QList<Key> keys;
        for (const QByteArray &name : names) {
            const xkb_keycode_t code = xkb_keymap_key_by_name(map.get(), name.constData());
            Key key;
            if (code != XKB_KEYCODE_INVALID) {
                key.code = int(code);
                key.plain = signWith(map.get(), state.get(), code, 0);
                key.shift = signWith(map.get(), state.get(), code, shift);
                if (third != 0) {
                    key.altGr = signWith(map.get(), state.get(), code, third);
                    key.altGrShift = signWith(map.get(), state.get(), code, third | shift);
                    if (key.altGr == key.plain) {
                        key.altGr = {};
                    }
                    if (key.altGrShift == key.shift || key.altGrShift == key.altGr) {
                        key.altGrShift = {};
                    }
                }
            }
            keys.append(key);
        }
        rows.append(keys);
    }
    return rows;
}

bool exists(const QString &layout, const QString &variant)
{
    static QHash<QString, bool> known;
    const QString id = layout + u'(' + variant;
    if (const auto one = known.constFind(id); one != known.constEnd()) {
        return *one;
    }
    const bool there = bool(make(layout, variant));
    known.insert(id, there);
    return there;
}

bool writesLatin(const QString &layout, const QString &variant)
{
    static QHash<QString, bool> known;
    const QString id = layout + u'(' + variant;
    if (const auto one = known.constFind(id); one != known.constEnd()) {
        return *one;
    }
    QSet<QString> signs;
    const auto rows = keysOf(layout, variant);
    for (const QList<Key> &row : rows) {
        for (const Key &key : row) {
            signs << key.plain.text << key.altGr.text;
        }
    }
    int found = 0;
    for (char16_t letter = u'a'; letter <= u'z'; ++letter) {
        found += signs.contains(QString(QChar(letter))) ? 1 : 0;
    }
    // (some languages do without q, w, x or y)
    const bool all = found >= 20;
    known.insert(id, all);
    return all;
}

QString nameOf(const QString &layout, const QString &variant)
{
    static QHash<QString, QString> known;
    const QString id = layout + u'(' + variant;
    if (const auto one = known.constFind(id); one != known.constEnd()) {
        return *one;
    }
    const Keymap map = make(layout, variant);
    const QString name = map ? QString::fromUtf8(xkb_keymap_layout_get_name(map.get(), 0)) : QString();
    known.insert(id, name);
    return name;
}

QStringList lost(const QString &layout, const QString &variant, const QStringList &before, const QStringList &after)
{
    const Keymap was = make(layout, variant, before);
    const Keymap is = make(layout, variant, after);
    if (!was || !is || !hasAltGr(was.get()) || hasAltGr(is.get())) {
        return {};
    }
    QSet<QString> near;
    QStringList far;
    const auto rows = keysOf(layout, variant, before);
    for (const QList<Key> &row : rows) {
        for (const Key &key : row) {
            near << key.plain.text << key.shift.text;
        }
    }
    for (const QList<Key> &row : rows) {
        for (const Key &key : row) {
            for (const Sign &sign : {key.altGr, key.altGrShift}) {
                // (the digits of other scripts are on the number pad, or are ours in their stead)
                const char32_t first = sign.text.toUcs4().value(0);
                if (!sign.text.isEmpty() && !(first > 0x7f && QChar::isDigit(first)) && !sign.waits && !near.contains(sign.text) && !far.contains(sign.text)) {
                    far.append(sign.text);
                }
            }
        }
    }
    // (an address and a password are written with these)
    static const QString common = u"@#€[]{}\\|~`$£%&<>^"_s;
    std::stable_sort(far.begin(), far.end(), [](const QString &one, const QString &other) {
        const auto rank = [](const QString &sign) {
            const qsizetype at = common.indexOf(sign);
            return at < 0 ? common.size() : at;
        };
        return rank(one) < rank(other);
    });
    return far;
}
}
