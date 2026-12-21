// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/LockControl.hpp"

namespace pane::shell {
LockControl::LockControl(QObject* parent) : SettingsClient{QStringLiteral("Lock"), parent} {
    watch("AutoLockPausedChanged");
    watch("LockAfterScreenOffChanged");
    reload();
}

void LockControl::reload() {
    enabled_ = call("GetLockAfterScreenOff").toBool();
    paused_ = call("GetAutoLockPaused").toBool();
    Q_EMIT changed();
}

void LockControl::setPaused(bool paused) {
    if (!call("SetAutoLockPaused", {paused}).toBool()) reload();
}
}
