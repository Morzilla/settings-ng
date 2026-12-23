/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "ngcontrol.h"
#include "checks.h"
#include "history.h"
#include "names.h"
#include "kcmmetadatahelpers.h"
#include "ngcategories.h"

#include <KPluginFactory>
#include <KPluginMetaData>

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

K_PLUGIN_CLASS_WITH_JSON(NgControl, "kcm_ngcontrol.json")

namespace
{
const QString Service = u"org.ng.settings.history"_s;
const QString Unit = u"ng-settings-history.service"_s;

QDBusMessage historyCall(const QString &method)
{
    return QDBusMessage::createMethodCall(Service, u"/History"_s, Service, method);
}

// systemd's manager of the user's session
QDBusMessage systemd(const QString &method, const QVariantList &arguments = {})
{
    QDBusMessage message = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s, method);
    message.setAutoStartService(false);
    message.setArguments(arguments);
    return QDBusConnection::sessionBus().call(message, QDBus::Block, 5000);
}

bool succeeded(const QDBusMessage &reply)
{
    if (reply.type() == QDBusMessage::ReplyMessage) {
        return true;
    }
    qWarning() << "systemd:" << reply.errorName() << reply.errorMessage();
    return false;
}
}

NgControl::NgControl(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
{
    setButtons(NoAdditionalButton);
    // (the same pages as the program itself lists)
    const QList<KPluginMetaData> plugins = findKCMsMetaData(SystemSettings);
    for (const KPluginMetaData &plugin : plugins) {
        if (plugin.isHidden()) {
            continue;
        }
        const QString name = NgCategories::nameOf(plugin.pluginId());
        m_pages.insert(plugin.pluginId(), QVariantMap{{u"name"_s, name.isEmpty() ? plugin.name() : name}, {u"icon"_s, plugin.iconName()}});
    }

    m_starting.setSingleShot(true);
    m_starting.setInterval(8000);
    connect(&m_starting, &QTimer::timeout, this, [this] {
        giveUpHistory();
    });

    auto bus = QDBusConnection::sessionBus();
    auto *watcher = new QDBusServiceWatcher(Service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceRegistered, this, [this] {
        m_appeared.start();
        serviceAppeared();
    });
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        if (m_history == "off"_L1) {
            return;
        }
        // (it takes its name first, and leaves at once when it finds that it cannot work)
        if (!m_stopping && m_appeared.isValid() && m_appeared.elapsed() < 5000) {
            giveUpHistory();
        } else {
            setHistory(u"off"_s);
        }
    });
    bus.connect(Service, u"/History"_s, Service, u"Changed"_s, this, SLOT(loadEntries()));

    if (bus.interface() && bus.interface()->isServiceRegistered(Service).value()) {
        serviceAppeared();
    } else if (!QFileInfo::exists(unitFile()) || !bus.interface() || !bus.interface()->isServiceRegistered(u"org.freedesktop.systemd1"_s).value()) {
        m_history = u"unavailable"_s;
    } else {
        m_history = u"off"_s;
    }
    if (m_history != "on"_L1) {
        // (the service takes the old entries away day by day; what was kept when it was switched off, only we can)
        NgHistory::forgetOldEntries(NgHistory::defaultFolder());
    }
    check();
}

QVariantMap NgControl::facts() const
{
    return m_facts;
}

QDateTime NgControl::checkedAt() const
{
    return m_checkedAt;
}

QVariantMap NgControl::pages() const
{
    return m_pages;
}

bool NgControl::canShowSpace() const
{
    return !QStandardPaths::findExecutable(u"filelight"_s).isEmpty();
}

QString NgControl::history() const
{
    return m_history;
}

bool NgControl::historyFailed() const
{
    return m_historyFailed;
}

bool NgControl::historyKept() const
{
    return m_history != "on"_L1 && QFileInfo::exists(NgHistory::entriesFile(NgHistory::defaultFolder()));
}

QVariantList NgControl::entries() const
{
    return m_entries;
}

int NgControl::entryCount() const
{
    return m_entryCount;
}

QString NgControl::entriesState() const
{
    return m_entriesState;
}

void NgControl::check()
{
    if (m_checking) {
        m_checkAgain = true; // (what is being read may be from before what was just done)
        return;
    }
    m_checking = true;
    NgChecks::read(this, [this](const QVariantMap &facts) {
        m_checking = false;
        m_checkedAt = QDateTime::currentDateTime();
        if (facts != m_facts) {
            m_facts = facts;
            Q_EMIT factsChanged();
        }
        Q_EMIT checkedAtChanged();
        if (m_checkAgain) {
            m_checkAgain = false;
            check();
        }
    });
}

bool NgControl::fix(const QString &what)
{
    const bool done = what == "nightLight"_L1 ? NgChecks::turnOnNightLight() : what == "lock"_L1 && NgChecks::turnOnScreenLock();
    // (KWin takes a moment to read its settings again)
    QTimer::singleShot(600, this, &NgControl::check);
    return done;
}

void NgControl::openPage(const QString &pluginId)
{
    // (the program is unique: started again with a page, the open window shows it)
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
}

void NgControl::showSpace()
{
    QProcess::startDetached(u"filelight"_s, {QDir::homePath()});
}

QString NgControl::unitFile() const
{
    return QDir::cleanPath(QFileInfo(metaData().fileName()).canonicalPath() + u'/' + QStringLiteral(NG_UNIT_FROM_PLUGIN));
}

void NgControl::setHistory(const QString &state, bool failed)
{
    if (state != "starting"_L1) {
        m_starting.stop();
    }
    if (state != "on"_L1) {
        m_entries.clear();
        m_entryCount = 0;
        m_entriesState = u"loading"_s;
        Q_EMIT entriesChanged();
    }
    m_history = state;
    m_historyFailed = failed;
    Q_EMIT historyChanged();
}

void NgControl::serviceAppeared()
{
    setHistory(u"on"_s);
    loadEntries();
}

// It did not start, or left at once: it is not left switched on either, to try again at every login while the page
// says that it is off.
void NgControl::giveUpHistory()
{
    systemd(u"StopUnit"_s, {Unit, u"replace"_s});
    systemd(u"DisableUnitFiles"_s, {QStringList{Unit}, false});
    systemd(u"Reload"_s);
    setHistory(u"off"_s, true);
}

// The unit is installed beside the program. Under /usr that is one of the folders where systemd looks for units, and
// its name is enough; under a prefix of the user's (~/.local/settings-ng) it is not, and systemd is given the whole
// path: it makes a link to it in ~/.config/systemd/user, and takes the link away when the unit is disabled. So no
// unit is copied around, and an update of the program updates the service too.
void NgControl::turnHistoryOn()
{
    m_appeared.invalidate();
    setHistory(u"starting"_s);
    m_starting.start();
    const QString file = unitFile();
    QDBusMessage ask = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
    ask << u"org.freedesktop.systemd1.Manager"_s << u"UnitPath"_s;
    const QDBusReply<QVariant> folders = QDBusConnection::sessionBus().call(ask, QDBus::Block, 5000);
    bool known = false;
    const QStringList list = folders.isValid() ? folders.value().toStringList() : QStringList();
    for (const QString &folder : list) {
        known = known || QFileInfo(folder).canonicalFilePath() == QFileInfo(file).canonicalPath();
    }
    // (force: a link left by a copy installed elsewhere is replaced)
    const bool enabled = succeeded(systemd(u"EnableUnitFiles"_s, {QStringList{known ? Unit : file}, false, true}));
    if (!enabled || !succeeded(systemd(u"Reload"_s)) || !succeeded(systemd(u"StartUnit"_s, {Unit, u"replace"_s}))) {
        giveUpHistory();
    }
}

void NgControl::turnHistoryOff(bool forget)
{
    m_stopping = true;
    const bool stopped = succeeded(systemd(u"StopUnit"_s, {Unit, u"replace"_s}));
    const bool disabled = succeeded(systemd(u"DisableUnitFiles"_s, {QStringList{Unit}, false}));
    systemd(u"Reload"_s);
    if (!stopped || !disabled) {
        m_stopping = false;
        m_historyFailed = true;
        Q_EMIT historyChanged();
        return;
    }
    // once it has gone: it may still be writing
    auto *timer = new QTimer(this);
    timer->setInterval(100);
    connect(timer, &QTimer::timeout, this, [this, timer, forget, tries = 0]() mutable {
        const auto *bus = QDBusConnection::sessionBus().interface();
        if (bus->isServiceRegistered(Service).value() && ++tries < 50) {
            return;
        }
        timer->deleteLater();
        const QString folder = NgHistory::defaultFolder();
        if (forget) {
            NgHistory::removeHistory(folder);
        } else {
            // (how things were now: turned on again in a month, it would take a month of changes for one)
            QFile::remove(NgHistory::snapshotFile(folder));
        }
        m_stopping = false;
        setHistory(u"off"_s);
    });
    timer->start();
}

void NgControl::forgetHistory()
{
    if (m_history == "on"_L1) {
        QDBusConnection::sessionBus().asyncCall(historyCall(u"Clear"_s)); // (it says "Changed", and the list follows)
    } else {
        NgHistory::removeHistory(NgHistory::defaultFolder());
        Q_EMIT historyChanged();
    }
}

void NgControl::showMore()
{
    m_limit += 50;
    loadEntries();
}

void NgControl::loadEntries()
{
    QDBusMessage message = historyCall(u"Entries"_s);
    message << m_limit;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        if (m_history != "on"_L1) {
            return;
        }
        if (reply.isError()) {
            m_entriesState = u"failed"_s;
            Q_EMIT entriesChanged();
            return;
        }
        QVariantList entries;
        const QJsonArray list = QJsonDocument::fromJson(reply.value().toUtf8()).array();
        for (const QJsonValue &json : list) {
            const NgHistory::Entry entry = NgHistory::entryFromJson(json.toObject());
            // the one that says most first; the same thing twice (the theme's files and the user's own) once
            QList<QVariantMap> all;
            for (const NgHistory::Change &change : entry.changes) {
                if (!change.companion) {
                    all.append(NgNames::describe(change));
                }
            }
            std::stable_sort(all.begin(), all.end(), [](const QVariantMap &a, const QVariantMap &b) {
                return a.value(u"rank"_s).toInt() < b.value(u"rank"_s).toInt();
            });
            QVariantList shown;
            QSet<QString> seen;
            for (const QVariantMap &words : std::as_const(all)) {
                const QString title = words.value(u"title"_s).toString();
                const QString whole = title + u'\n' + words.value(u"to"_s).toString() + u'\n' + words.value(u"from"_s).toString();
                if (seen.contains(words.value(u"many"_s).toBool() ? title : whole)) {
                    continue;
                }
                seen << title << whole;
                shown.append(words);
            }
            entries.append(QVariantMap{
                {u"id"_s, entry.id},
                {u"time"_s, QDateTime::fromMSecsSinceEpoch(entry.time)},
                {u"undoOf"_s, entry.undoOf},
                {u"state"_s, json["state"_L1].toString()},
                {u"undoable"_s, json["undoable"_L1].toBool()},
                {u"changes"_s, shown},
            });
        }
        m_entries = entries;
        m_entriesState = u"ready"_s;
        m_entryCount = qMax(m_entryCount, int(entries.size()));
        Q_EMIT entriesChanged();
    });

    auto *counter = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(historyCall(u"Count"_s)), this);
    connect(counter, &QDBusPendingCallWatcher::finished, this, [this, counter] {
        counter->deleteLater();
        const QDBusPendingReply<int> reply = *counter;
        if (m_history == "on"_L1 && !reply.isError() && reply.value() != m_entryCount) {
            m_entryCount = reply.value();
            Q_EMIT entriesChanged();
        }
    });
}

void NgControl::undo(qlonglong id, bool force)
{
    QDBusMessage message = historyCall(u"Undo"_s);
    message << id << force;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, id] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        const QJsonObject answer = reply.isError() ? QJsonObject() : QJsonDocument::fromJson(reply.value().toUtf8()).object();
        QVariantList what;
        const QJsonArray taken = answer["taken"_L1].toArray();
        for (const QJsonValue &json : taken) {
            what.append(QVariantMap{{u"key"_s, json["key"_L1].toString()}, {u"holder"_s, json["action"_L1].toString()}, {u"program"_s, json["program"_L1].toString()}});
        }
        const QJsonArray changed = answer["changed"_L1].toArray();
        for (const QJsonValue &json : changed) {
            // (in words, as a change from what is there now to what would come back)
            QJsonObject back = json.toObject();
            back.insert(u"after"_s, json["before"_L1]);
            back.insert(u"before"_s, json["now"_L1]);
            const NgHistory::Entry entry = NgHistory::entryFromJson({{u"id"_s, 1}, {u"changes"_s, QJsonArray{back}}});
            what.append(NgNames::describe(entry.changes.constFirst()));
        }
        const QString result = answer["result"_L1].toString();
        Q_EMIT undone(id, result.isEmpty() ? u"unanswered"_s : result, what);
        QTimer::singleShot(600, this, &NgControl::check); // (it may have been one of the things checked)
    });
}

#include "ngcontrol.moc"
