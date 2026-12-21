// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/AudioControl.hpp"
#include <QTimer>
#include <QVariantMap>
namespace pane::shell {
namespace {
constexpr int writeIntervalMs = 60;
// Longer than one round trip of a write and the refresh it triggers.
constexpr int settleMs = 300;
// How long a chosen output may wait to become the default.
constexpr int defaultWaitMs = 3000;
}
AudioControl::AudioControl(QObject* parent)
    : SettingsClient{QStringLiteral("Audio"), parent}, throttle_{new QTimer{this}}, settle_{new QTimer{this}} {
    throttle_->setSingleShot(true);
    throttle_->setInterval(writeIntervalMs);
    connect(throttle_, &QTimer::timeout, this, &AudioControl::flush);
    settle_->setSingleShot(true);
    settle_->setInterval(settleMs);
    // Once writes have settled, show what the daemon has.
    connect(settle_, &QTimer::timeout, this, &AudioControl::readVolume);
    watch("AvailableChanged");
    watch("DevicesChanged");
    watch("VolumeChanged");
    reload();
}
void AudioControl::reload() {
    const bool available = call("GetAvailable").toBool();
    if (available != available_) {
        available_ = available;
        Q_EMIT availableChanged();
    }
    const QVariantList devices = callMapList("GetDevices");
    if (devices != devices_) {
        devices_ = devices;
        Q_EMIT devicesChanged();
    }
    QString defaultDevice;
    bool requestedPresent = false;
    for (const QVariant& each : std::as_const(devices_)) {
        const QVariantMap device = each.toMap();
        const QString name = device.value(QStringLiteral("device")).toString();
        if (name == requestedDefault_) requestedPresent = true;
        if (device.value(QStringLiteral("default")).toBool()) defaultDevice = name;
    }
    // The slider controls the default output. A device just chosen stays
    // selected until the server reports it as default (or it goes away).
    // The wait ends when the default changed (to the chosen device or,
    // because something else decided, to another one) or the chosen
    // device went away.
    if (defaultDevice != defaultAtRequest_ || !requestedPresent) requestedDefault_.clear();
    const QString wanted = requestedDefault_.isEmpty() ? defaultDevice : requestedDefault_;
    if (selected_ != wanted) {
        // A slider value still waiting to be written belongs to the old device.
        if (throttle_->isActive()) {
            throttle_->stop();
            flush();
        }
        selected_ = wanted;
        settle_->stop();
        Q_EMIT selectedChanged();
    }
    readVolume();
}
void AudioControl::readVolume() {
    // While a slider write is still on its way, keep showing the value the
    // user set instead of the older one the daemon reports (D31).
    if (pending_ >= 0.0 || throttle_->isActive() || settle_->isActive()) return;
    double volume = -1.0;
    bool muted = false;
    if (!selected_.isEmpty()) {
        const QVariant value = call("GetVolume", {selected_});
        volume = value.isValid() ? value.toDouble() : -1.0;
        muted = call("GetMuted", {selected_}).toBool();
    }
    if (qFuzzyCompare(volume + 2.0, volume_ + 2.0) && muted == muted_) return;
    volume_ = volume;
    muted_ = muted;
    Q_EMIT volumeChanged();
}
void AudioControl::select(const QString& device) {
    if (device == selected_) return;
    // A slider value still waiting to be written belongs to the old device.
    if (throttle_->isActive()) {
        throttle_->stop();
        flush();
    }
    if (!call("SetDefaultDevice", {device}).toBool()) return;
    QString currentDefault;
    for (const QVariant& each : std::as_const(devices_)) {
        const QVariantMap row = each.toMap();
        if (row.value(QStringLiteral("default")).toBool())
            currentDefault = row.value(QStringLiteral("device")).toString();
    }
    requestedDefault_ = device;
    defaultAtRequest_ = currentDefault;
    // The sound server answers within milliseconds; if it never takes the
    // choice, the slider goes back to the real default.
    const quint64 request = ++defaultRequest_;
    QTimer::singleShot(defaultWaitMs, this, [this, request] {
        // Only for the latest choice: an older timer must not end a newer wait.
        if (request != defaultRequest_ || requestedDefault_.isEmpty()) return;
        requestedDefault_.clear();
        reload();
    });
    selected_ = device;
    // Settling concerns the old device's write, not this one.
    settle_->stop();
    Q_EMIT selectedChanged();
    readVolume();
}
void AudioControl::setVolume(double value) {
    pending_ = value;
    if (!qFuzzyCompare(value + 2.0, volume_ + 2.0)) {
        volume_ = value;
        Q_EMIT volumeChanged();
    }
    if (!throttle_->isActive()) throttle_->start();
}
void AudioControl::setMuted(bool muted) {
    if (!selected_.isEmpty()) call("SetMuted", {selected_, muted});
}
void AudioControl::flush() {
    const double value = pending_;
    // Cleared first: a value left behind would hide the daemon's values.
    pending_ = -1.0;
    if (selected_.isEmpty() || value < 0.0) return;
    // SetVolume only queues the change in the sound server, so reading the
    // volume back here would return the old value and move the slider back.
    // The daemon's VolumeChanged signal brings the new value (D31).
    call("SetVolume", {selected_, value});
    settle_->start();
}
}
