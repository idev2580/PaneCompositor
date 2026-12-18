#include "pane/shell/AudioControl.hpp"
#include <QTimer>
#include <QVariantMap>
namespace pane::shell {
namespace {
constexpr int writeIntervalMs = 60;
// Longer than one round trip of a write and the refresh it triggers.
constexpr int settleMs = 300;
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
    bool selectedPresent = false;
    QString defaultDevice;
    for (const QVariant& each : std::as_const(devices_)) {
        const QVariantMap device = each.toMap();
        const QString name = device.value(QStringLiteral("device")).toString();
        if (name == selected_) selectedPresent = true;
        if (device.value(QStringLiteral("default")).toBool()) defaultDevice = name;
    }
    // Follow the sound server's default device until the user picks
    // another one; fall back to it when the picked one goes away. Unlike
    // plasma-pa, picking a device does not make it the default (D33).
    if ((!selectedPresent || !userSelected_) && selected_ != defaultDevice) {
        // A slider value still waiting to be written belongs to the old device.
        if (throttle_->isActive()) {
            throttle_->stop();
            flush();
        }
        selected_ = defaultDevice;
        settle_->stop();
        userSelected_ = false;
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
    // Picking the device already shown changes nothing, so the slider
    // keeps following the default device.
    if (device == selected_) return;
    // Picking the default device means following the default again.
    bool isDefault = false;
    for (const QVariant& each : std::as_const(devices_)) {
        const QVariantMap row = each.toMap();
        if (row.value(QStringLiteral("device")).toString() == device)
            isDefault = row.value(QStringLiteral("default")).toBool();
    }
    userSelected_ = !isDefault;
    // A slider value still waiting to be written belongs to the old device.
    if (throttle_->isActive()) {
        throttle_->stop();
        flush();
    }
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
