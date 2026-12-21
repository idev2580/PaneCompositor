// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/BrightnessControl.hpp"
#include <QTimer>
#include <QVariantMap>
namespace pane::shell {
namespace {
constexpr int writeIntervalMs = 60;
// Longer than one round trip of a write and the refresh it triggers.
constexpr int settleMs = 300;
}
BrightnessControl::BrightnessControl(QObject* parent)
    : SettingsClient{QStringLiteral("Brightness"), parent}, throttle_{new QTimer{this}}, settle_{new QTimer{this}} {
    throttle_->setSingleShot(true);
    throttle_->setInterval(writeIntervalMs);
    connect(throttle_, &QTimer::timeout, this, &BrightnessControl::flush);
    settle_->setSingleShot(true);
    settle_->setInterval(settleMs);
    // Once writes have settled, show what the daemon has.
    connect(settle_, &QTimer::timeout, this, &BrightnessControl::readBrightness);
    watch("DevicesChanged");
    watch("BrightnessChanged");
    reload();
}
void BrightnessControl::reload() {
    const QVariantList devices = callMapList("GetDevices");
    if (devices != devices_) {
        devices_ = devices;
        Q_EMIT devicesChanged();
    }
    bool selectedPresent = false;
    QString firstOutput;
    QString internalOutput;
    for (const QVariant& each : std::as_const(devices_)) {
        const QVariantMap device = each.toMap();
        const QString output = device.value(QStringLiteral("output")).toString();
        if (output == selected_) selectedPresent = true;
        if (firstOutput.isEmpty()) firstOutput = output;
        if (internalOutput.isEmpty() && device.value(QStringLiteral("internal")).toBool()) internalOutput = output;
    }
    if (!selectedPresent) {
        // The output a pending slider value was meant for is gone, so the
        // value must not be written to the newly selected one.
        throttle_->stop();
        settle_->stop();
        pending_ = -1.0;
        selected_ = internalOutput.isEmpty() ? firstOutput : internalOutput;
        Q_EMIT selectedChanged();
    }
    readBrightness();
}
void BrightnessControl::readBrightness() {
    // While a slider write is still on its way, keep showing the value the
    // user set instead of the older one the daemon reports (D31).
    if (pending_ >= 0.0 || throttle_->isActive() || settle_->isActive()) return;
    double value = -1.0;
    if (!selected_.isEmpty()) {
        const QVariant reply = call("GetBrightness", {selected_});
        value = reply.isValid() ? reply.toDouble() : -1.0;
    }
    if (qFuzzyCompare(value + 2.0, brightness_ + 2.0)) return;
    brightness_ = value;
    Q_EMIT brightnessChanged();
}
void BrightnessControl::select(const QString& output) {
    if (output == selected_) return;
    // A slider value still waiting to be written belongs to the old device.
    if (throttle_->isActive()) {
        throttle_->stop();
        flush();
    }
    selected_ = output;
    // Settling concerns the old output's write, not this one.
    settle_->stop();
    Q_EMIT selectedChanged();
    readBrightness();
}
void BrightnessControl::setBrightness(double value) {
    pending_ = value;
    if (!qFuzzyCompare(value + 2.0, brightness_ + 2.0)) {
        brightness_ = value;
        Q_EMIT brightnessChanged();
    }
    if (!throttle_->isActive()) throttle_->start();
}
void BrightnessControl::flush() {
    const double value = pending_;
    // Cleared first: a value left behind would hide the daemon's values.
    pending_ = -1.0;
    if (selected_.isEmpty() || value < 0.0) return;
    // The daemon answers with BrightnessChanged, which brings the stored
    // value back through reload() (D31).
    call("SetBrightness", {selected_, value});
    settle_->start();
}
}
