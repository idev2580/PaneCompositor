// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/BatteryControl.hpp"
#include <QDBusArgument>
#include <QVariantMap>
namespace pane::shell {
BatteryControl::BatteryControl(QObject* parent) : SettingsClient{QStringLiteral("Battery"), parent} {
    watch("StateChanged");
    reload();
}
void BatteryControl::reload() {
    const QVariantMap state = qdbus_cast<QVariantMap>(call("GetState"));
    present_ = state.value(QStringLiteral("present")).toBool();
    percentage_ = state.value(QStringLiteral("percentage")).toDouble();
    Q_EMIT stateChanged();
}
}
