/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "systemsounds.h"

#include <KPluginFactory>
#include <KQuickConfigModule>

#include <QCoreApplication>
#include <QProcess>

// Settings NG's sound page: what it shows comes from Plasma's audio module, in QML (ui/main.qml), but for the system's sounds
class NgSound : public KQuickConfigModule
{
    Q_OBJECT
    Q_PROPERTY(SystemSounds *sounds MEMBER m_sounds CONSTANT)
public:
    NgSound(QObject *parent, const KPluginMetaData &data)
        : KQuickConfigModule(parent, data)
        , m_sounds(new SystemSounds(this))
    {
        setButtons(NoAdditionalButton);
    }

    // another page of the settings (the program is unique: started again with a page, the open window shows it)
    Q_INVOKABLE void openPage(const QString &pluginId)
    {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
    }

private:
    SystemSounds *const m_sounds;
};

K_PLUGIN_CLASS_WITH_JSON(NgSound, "kcm_ngsound.json")

#include "ngsound.moc"
