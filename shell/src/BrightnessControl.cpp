#include "pane/shell/BrightnessControl.hpp"
#include <QTimer>
#include <QVariantMap>
namespace pane::shell {
namespace {
constexpr int writeIntervalMs = 60;
}
BrightnessControl::BrightnessControl(QObject* parent)
    : SettingsClient{QStringLiteral("Brightness"), parent}, throttle_{new QTimer{this}} {
    throttle_->setSingleShot(true);
    throttle_->setInterval(writeIntervalMs);
    connect(throttle_, &QTimer::timeout, this, &BrightnessControl::flush);
    watch("DevicesChanged");
    watch("BrightnessChanged");
    reload();
}
void BrightnessControl::reload() {
    devices_ = callMapList("GetDevices");
    Q_EMIT devicesChanged();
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
        selected_ = internalOutput.isEmpty() ? firstOutput : internalOutput;
        Q_EMIT selectedChanged();
    }
    readBrightness();
}
void BrightnessControl::readBrightness() {
    const double value = selected_.isEmpty() ? -1.0 : call("GetBrightness", {selected_}).toDouble();
    if (qFuzzyCompare(value + 2.0, brightness_ + 2.0)) return;
    brightness_ = value;
    Q_EMIT brightnessChanged();
}
void BrightnessControl::select(const QString& output) {
    if (output == selected_) return;
    selected_ = output;
    Q_EMIT selectedChanged();
    readBrightness();
}
void BrightnessControl::setBrightness(double value) {
    pending_ = value;
    if (!throttle_->isActive()) throttle_->start();
}
void BrightnessControl::flush() {
    if (selected_.isEmpty() || pending_ < 0.0) return;
    call("SetBrightness", {selected_, pending_});
    pending_ = -1.0;
}
}
