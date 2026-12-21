// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/SettingsClient.hpp"
class QTimer;
namespace pane::shell {
// QML-facing output volume backed by org.pane.Settings.Audio.
// devices entries: {device, label, default}. The slider controls the
// sound server's default output; choosing a device makes it the default
// (as plasma-pa does, docs/design/ControlPanel.md D41).
// volume is 0.0-1.0, or -1 while unknown. Slider writes are coalesced.
class AudioControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString selected READ selected NOTIFY selectedChanged)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY volumeChanged)
public:
    explicit AudioControl(QObject* parent = nullptr);
    bool available() const { return available_; }
    QVariantList devices() const { return devices_; }
    QString selected() const { return selected_; }
    double volume() const { return volume_; }
    bool muted() const { return muted_; }
    Q_INVOKABLE void select(const QString& device);
    Q_INVOKABLE void setVolume(double value);
    Q_INVOKABLE void setMuted(bool muted);
Q_SIGNALS:
    void availableChanged();
    void devicesChanged();
    void selectedChanged();
    void volumeChanged();
protected:
    void reload() override;
private:
    void readVolume();
    void flush();
    bool available_{false};
    QVariantList devices_;
    QString selected_;
    double volume_{-1.0};
    bool muted_{false};
    double pending_{-1.0};
    // Device the user chose, shown as selected until the sound server
    // reports it as its default.
    QString requestedDefault_;
    // The default when the user chose: any change of it ends the wait.
    QString defaultAtRequest_;
    // Counts choices, so a fallback timer belongs to one of them.
    quint64 defaultRequest_{0};
    QTimer* throttle_;
    // Runs for a short time after each write: values the daemon reports
    // meanwhile can still be from before the write, so they are not shown.
    QTimer* settle_;
};
}
