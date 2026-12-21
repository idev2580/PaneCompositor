// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/BatteryControl.hpp"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QVariantMap>
namespace pane::shell {
namespace {
constexpr const char* settingsService = "org.pane.Settings";
constexpr const char* powerObjectPath = "/org/pane/Settings/Power";
constexpr const char* powerInterface = "org.pane.Settings.Power";
}
BatteryControl::BatteryControl(QObject* parent) : SettingsClient{QStringLiteral("Battery"), parent} {
    watch("StateChanged");
    QDBusConnection::sessionBus().connect(QString::fromLatin1(settingsService),
        QString::fromLatin1(powerObjectPath), QString::fromLatin1(powerInterface),
        QStringLiteral("ShowBatteryPercentageChanged"), this, SLOT(reloadShowPercentage()));
    reload();
}
void BatteryControl::reload() {
    const QVariantMap state = qdbus_cast<QVariantMap>(call("GetState"));
    present_ = state.value(QStringLiteral("present")).toBool();
    percentage_ = state.value(QStringLiteral("percentage")).toDouble();
    Q_EMIT stateChanged();
    reloadShowPercentage();
}
void BatteryControl::reloadShowPercentage() {
    QDBusMessage message = QDBusMessage::createMethodCall(
        QString::fromLatin1(settingsService),
        QString::fromLatin1(powerObjectPath),
        QString::fromLatin1(powerInterface),
        QStringLiteral("GetShowBatteryPercentage"));
    const QDBusReply<bool> reply = QDBusConnection::sessionBus().call(message);
    if (!reply.isValid()) return;
    if (showPercentage_ != reply.value()) {
        showPercentage_ = reply.value();
        Q_EMIT showPercentageChanged();
    }
}
}
