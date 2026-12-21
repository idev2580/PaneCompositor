// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/OskControl.hpp"

namespace pane::shell {
namespace {

bool isValidOskMode(const QString& mode) {
    return mode == QStringLiteral("disabled") ||
        mode == QStringLiteral("auto") ||
        mode == QStringLiteral("enabled") ||
        mode == QStringLiteral("pinned");
}

} // namespace

OskControl::OskControl(QObject* parent) : SettingsClient{QStringLiteral("Inputs"), parent} {
    watch("OskModeChanged");
    watch("HasPhysicalKeyboardChanged");
    reload();
}

void OskControl::reload() {
    const QVariant modeValue = call("GetOskMode");
    if (!modeValue.isValid()) {
        available_ = false;
        Q_EMIT stateChanged();
        return;
    }
    const QString nextMode = modeValue.toString();
    available_ = isValidOskMode(nextMode);
    if (available_) {
        mode_ = nextMode;
    }
    const QVariant physical = call("GetHasPhysicalKeyboard");
    if (physical.isValid()) {
        hasPhysicalKeyboard_ = physical.toBool();
    }
    Q_EMIT stateChanged();
}

void OskControl::setMode(const QString& mode) {
    if (!isValidOskMode(mode)) return;
    call("SetOskMode", {mode});
}

void OskControl::toggleEnabled(bool value) {
    setMode(value ? QStringLiteral("enabled") : QStringLiteral("disabled"));
}

} // namespace pane::shell
