/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// ng-settings-history: keeps the history of the settings that change, while the user wants it. Started by its systemd
// user unit, which Settings NG's page "Check-up" turns on and off; never by the bus, or asking it something would
// start it again.

#include "history.h"
#include "settings.h"
#include "tellers.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>
#include <QJsonDocument>
#include <QStandardPaths>

#include <algorithm>

#include <sys/stat.h>

using namespace Qt::StringLiterals;

// what trying again would not cure: the unit does not start it again after this (RestartPreventExitStatus)
constexpr int NoUseTryingAgain = 78;

namespace
{
// The sticky keys go off, and one may be held down by them: KWin lets go of it only when told that none is to stay held.
// It is told so for a moment, as the page "Accessibility" does.
void letGoOfHeldKeys(const QList<NgHistory::Change> &changes)
{
    const bool off = std::any_of(changes.cbegin(), changes.cend(), [](const NgHistory::Change &change) {
        return change.file == "kaccessrc"_L1 && change.group == "Keyboard"_L1 && change.key == "StickyKeys"_L1 && change.before.raw == "true"_L1;
    });
    const NgAccess::Settings now = NgAccess::read();
    if (!off || now.sticky || !now.holds || now.locked.contains(u"holds"_s)) {
        return;
    }
    const NgAccess::Kept holds = NgAccess::keepHolds();
    if (NgAccess::write(NgAccess::holdsOff())) {
        // (it takes what it is sent in turn: once this is answered, it has read the file)
        QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Effects"_s, u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
        message.setArguments({u"org.kde.kwin.Effects"_s});
        message.setAutoStartService(false);
        QDBusConnection::sessionBus().call(message, QDBus::Block, 1000);
        NgAccess::putBack({holds});
    }
}
}

class Service : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ng.settings.history")

public:
    explicit Service(NgHistory::History *history)
        : m_history(history)
    {
        connect(history, &NgHistory::History::changed, this, &Service::Changed);
    }

public Q_SLOTS:
    // the newest entries, as JSON (see History::entries)
    Q_SCRIPTABLE QString Entries(int limit)
    {
        return QString::fromUtf8(QJsonDocument(m_history->entries(qBound(0, limit, 2000))).toJson(QJsonDocument::Compact));
    }
    Q_SCRIPTABLE int Count()
    {
        return m_history->count();
    }
    // puts one entry back; the answer, as JSON, is History::undo's
    Q_SCRIPTABLE QString Undo(qlonglong id, bool force)
    {
        return QString::fromUtf8(QJsonDocument(m_history->undo(id, force)).toJson(QJsonDocument::Compact));
    }
    Q_SCRIPTABLE void Clear()
    {
        m_history->clear();
    }

Q_SIGNALS:
    Q_SCRIPTABLE void Changed();

private:
    NgHistory::History *m_history;
};

int main(int argc, char **argv)
{
    ::umask(0077); // (nothing it writes is for others, not even for a moment)
    QCoreApplication app(argc, argv);
    app.setApplicationName(u"ng-settings-history"_s);

    auto bus = QDBusConnection::sessionBus();
    // the name first: a second one started by mistake must not touch the files
    if (!bus.registerService(u"org.ng.settings.history"_s)) {
        qWarning() << "already running, or no session bus";
        return NoUseTryingAgain;
    }
    NgHistory::History history(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation), NgHistory::defaultFolder());
    history.setTellers(NgHistory::askForShortcuts, [](const QList<NgHistory::Change> &changes) {
        letGoOfHeldKeys(changes);
        return NgHistory::tellPrograms(changes);
    });
    history.setHolders(NgHistory::shortcutHolders);
    if (!history.start()) {
        return NoUseTryingAgain;
    }
    Service service(&history);
    bus.registerObject(u"/History"_s, &service, QDBusConnection::ExportScriptableContents);
    // (the session's bus is gone: so is the session)
    bus.connect(QString(), u"/org/freedesktop/DBus/Local"_s, u"org.freedesktop.DBus.Local"_s, u"Disconnected"_s, &app, SLOT(quit()));
    return app.exec();
}

#include "main.moc"
