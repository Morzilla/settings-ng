/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include <KConfigWatcher>
#include <KQuickConfigModule>

#include <QColor>
#include <QImage>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>

#include "lookundo.h"
#include "themes.h"

class KDarkLightScheduleProvider;

// Settings NG, Look: the theme, light or dark, the accent colour, the wallpaper and the names of the rest. Everything is
// applied at once with KDE's own tools; what was there before is kept, to go back to it.
class NgLook : public KQuickConfigModule
{
    Q_OBJECT
    // each: id, name, preview, whole, dark, layout, colours, changes (the parts that would change), missing (the parts
    // that are not installed), leavesNg (Breeze NG would no longer be in use)
    Q_PROPERTY(QVariantList themes READ themes NOTIFY changed)
    Q_PROPERTY(QString theme READ theme NOTIFY changed)
    // "light", "dark", "auto", and the themes behind the first two
    Q_PROPERTY(QString mode READ mode NOTIFY changed)
    Q_PROPERTY(QString lightTheme READ lightTheme NOTIFY changed)
    Q_PROPERTY(QString darkTheme READ darkTheme NOTIFY changed)
    // when the automatic change happens next: "at" (invalid: not known), "dark" (what it changes to)
    Q_PROPERTY(QVariantMap next READ next NOTIFY nextChanged)
    // where the accent colour comes from: "theme", "wallpaper", "own"
    Q_PROPERTY(QString accentSource READ accentSource NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor themeAccent READ themeAccent NOTIFY changed)
    // the colour scheme in use, when its file is not there any more
    Q_PROPERTY(QString lostScheme READ lostScheme NOTIFY changed)
    // "kind": "picture", "colour", "other", "" (Plasma does not answer); "picture", "colour", "name"
    Q_PROPERTY(QVariantMap wallpaper READ wallpaper NOTIFY wallpaperChanged)
    // the wallpaper's picture, tiny: to take its colours from
    Q_PROPERTY(QImage wallpaperTiny MEMBER m_tiny NOTIFY tinyChanged)
    // the parts (as in "changes") chosen on their own, that the next change of theme replaces
    Q_PROPERTY(QStringList ownParts READ ownParts NOTIFY changed)
    // the names in use of "icons", "pointer", "fonts", "frames", "panel", "start", "colours", "style"
    Q_PROPERTY(QVariantMap pieces READ pieces NOTIFY changed)
    // what is being done: "theme", "mode", "accent", "undo"; empty: nothing
    Q_PROPERTY(QString busy READ busy NOTIFY busyChanged)
    // what did not work, the same words
    Q_PROPERTY(QString failure READ failure NOTIFY busyChanged)
    // what can be taken back, newest first: "kind", "name", "layout", "replaced" (the
    // parts chosen on their own that it replaced)
    Q_PROPERTY(QVariantList undoable READ undoable NOTIFY undoableChanged)

public:
    NgLook(QObject *parent, const KPluginMetaData &data);
    ~NgLook() override;

    QVariantList themes() const;
    QString theme() const;
    QString mode() const;
    QString lightTheme() const;
    QString darkTheme() const;
    QVariantMap next() const;
    QString accentSource() const;
    QColor accent() const;
    QColor themeAccent() const;
    QString lostScheme() const;
    QVariantMap wallpaper() const;
    QStringList ownParts() const;
    QVariantMap pieces() const;
    QString busy() const;
    QString failure() const;
    QVariantList undoable() const;

    Q_INVOKABLE void setMode(const QString &mode);
    // the theme of the day or of the night, while the change is automatic
    Q_INVOKABLE void setThemeFor(bool dark, const QString &id);
    Q_INVOKABLE void applyTheme(const QString &id, bool layout);
    // source: as accentSource; the colour counts for "own" alone
    Q_INVOKABLE void setAccent(const QString &source, const QColor &colour = QColor());
    // the last "count" changes
    Q_INVOKABLE void undo(int count);
    Q_INVOKABLE void keep(); // (no more undo)
    Q_INVOKABLE void openPage(const QString &pluginId);
    // where the hours of day and night are set
    Q_INVOKABLE void openHours();
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void changed();
    void nextChanged();
    void wallpaperChanged();
    void tinyChanged();
    void busyChanged();
    void undoableChanged();

private Q_SLOTS:
    void readWallpapers();

private:
    using Done = std::function<void(bool)>;
    // expected: LookUndo::Pending
    void change(const QString &kind, const QString &name, bool layout, const QVariantMap &expected, const std::function<void(const Done &)> &action);
    // a change begun before this page was opened, on the home or on this same page: true when there is one
    bool takeUp();
    void settle(int waited);
    void finish(const LookUndo::Shot &after);
    void fail();
    void read();
    void readNext();
    void askWallpapers(const std::function<void()> &done);
    QVariantMap describeWallpaper(const QVariantMap &answer) const;

    QList<NgThemes::Theme> m_installed;
    QVariantList m_themes;
    QString m_theme;
    QString m_mode;
    NgThemes::Pair m_pair;
    QVariantMap m_next;
    QString m_accentSource;
    QColor m_accent;
    QColor m_themeAccent;
    QString m_lostScheme;
    QVariantMap m_wallpaper;
    void shrink();
    QImage m_tiny;
    QUrl m_tinyOf;
    QStringList m_ownParts;
    QVariantMap m_pieces;
    QString m_busy;
    QString m_failure;

    LookUndo m_undo;
    LookUndo::Wallpapers m_wallpapers;
    // the change that is being made
    struct {
        LookUndo::Pending what;
        LookUndo::Shot last;
        bool takenUp = false;
    } m_doing;
    QMap<QString, std::function<void()>> m_then; // by kind: what was chosen while a change was being made
    QTimer m_settle;
    QTimer m_readSoon;
    KConfigWatcher::Ptr m_watcher;
    std::unique_ptr<KDarkLightScheduleProvider> m_schedule;
};
