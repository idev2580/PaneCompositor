#include "pane/shell/AudioControl.hpp"
#include <QTimer>
#include <QVariantMap>
namespace pane::shell {
namespace {
constexpr int writeIntervalMs = 60;
}
AudioControl::AudioControl(QObject* parent)
    : SettingsClient{QStringLiteral("Audio"), parent}, throttle_{new QTimer{this}} {
    throttle_->setSingleShot(true);
    throttle_->setInterval(writeIntervalMs);
    connect(throttle_, &QTimer::timeout, this, &AudioControl::flush);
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
    devices_ = callMapList("GetDevices");
    Q_EMIT devicesChanged();
    bool selectedPresent = false;
    QString defaultDevice;
    for (const QVariant& each : std::as_const(devices_)) {
        const QVariantMap device = each.toMap();
        const QString name = device.value(QStringLiteral("device")).toString();
        if (name == selected_) selectedPresent = true;
        if (device.value(QStringLiteral("default")).toBool()) defaultDevice = name;
    }
    if (!selectedPresent) {
        selected_ = defaultDevice;
        Q_EMIT selectedChanged();
    }
    readVolume();
}
void AudioControl::readVolume() {
    volume_ = selected_.isEmpty() ? -1.0 : call("GetVolume", {selected_}).toDouble();
    muted_ = !selected_.isEmpty() && call("GetMuted", {selected_}).toBool();
    Q_EMIT volumeChanged();
}
void AudioControl::select(const QString& device) {
    if (device == selected_) return;
    selected_ = device;
    Q_EMIT selectedChanged();
    readVolume();
}
void AudioControl::setVolume(double value) {
    pending_ = value;
    if (!throttle_->isActive()) throttle_->start();
}
void AudioControl::setMuted(bool muted) {
    if (!selected_.isEmpty()) call("SetMuted", {selected_, muted});
}
void AudioControl::flush() {
    if (selected_.isEmpty() || pending_ < 0.0) return;
    call("SetVolume", {selected_, pending_});
    pending_ = -1.0;
}
}
