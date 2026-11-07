/*
    SPDX-FileCopyrightText: 2010 Fredrik Höglund <fredrik@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "gpublur_config.h"

#include "config-kwin.h"

// KConfigSkeleton
#include "gpublurconfig.h"

#include <KPluginFactory>

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QPushButton>
#include <kwineffects_interface.h>

K_PLUGIN_CLASS(KWin::GpuBlurEffectConfig)

namespace KWin
{

GpuBlurEffectConfig::GpuBlurEffectConfig(QObject *parent, const KPluginMetaData &data)
    : KCModule(parent, data)
{
    ui.setupUi(widget());
    GpuBlurConfig::instance(KWIN_CONFIG);
    addConfig(GpuBlurConfig::self(), widget());
    connect(ui.detectButton, &QPushButton::clicked, this, &GpuBlurEffectConfig::detectWindow);
}

// Like the window rules' "Detect Window Properties": KWin lets the user click a window and says
// what it is.
void GpuBlurEffectConfig::detectWindow()
{
    QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"),
                                                          QStringLiteral("/KWin"),
                                                          QStringLiteral("org.kde.KWin"),
                                                          QStringLiteral("queryWindowInfo"));
    auto watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    ui.detectButton->setEnabled(false);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *self) {
        self->deleteLater();
        ui.detectButton->setEnabled(true);
        const QDBusPendingReply<QVariantMap> reply = *self;
        const QString windowClass = reply.isValid() ? reply.value().value(QStringLiteral("resourceClass")).toString() : QString();
        if (windowClass.isEmpty() || ui.kcfg_Blacklist->items().contains(windowClass, Qt::CaseInsensitive)) {
            return;
        }
        ui.kcfg_Blacklist->setItems(ui.kcfg_Blacklist->items() << windowClass);
        setNeedsSave(true);
    });
}

GpuBlurEffectConfig::~GpuBlurEffectConfig()
{
}

void GpuBlurEffectConfig::save()
{
    KCModule::save();

    OrgKdeKwinEffectsInterface interface(QStringLiteral("org.kde.KWin"),
                                         QStringLiteral("/Effects"),
                                         QDBusConnection::sessionBus());
    interface.reconfigureEffect(QStringLiteral("gpublur"));
    // GPU Wobbly Windows frosts with these settings too
    interface.reconfigureEffect(QStringLiteral("gpuwobbly"));
}

} // namespace KWin

#include "gpublur_config.moc"

#include "moc_gpublur_config.cpp"
