/*
    SPDX-FileCopyrightText: 2026 Morzilla
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include <KPluginFactory>
#include <KQuickConfigModule>

#include <QCoreApplication>
#include <QProcess>

// Settings NG's sound page: everything it shows comes from Plasma's audio module, in QML (ui/main.qml)
class NgSound : public KQuickConfigModule
{
    Q_OBJECT
public:
    NgSound(QObject *parent, const KPluginMetaData &data)
        : KQuickConfigModule(parent, data)
    {
        setButtons(NoAdditionalButton);
    }

    // another page of the settings (the program is unique: started again with a page, the open window shows it)
    Q_INVOKABLE void openPage(const QString &pluginId)
    {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {pluginId});
    }
};

K_PLUGIN_CLASS_WITH_JSON(NgSound, "kcm_ngsound.json")

#include "ngsound.moc"
