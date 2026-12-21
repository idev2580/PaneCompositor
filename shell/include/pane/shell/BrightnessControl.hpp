// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/SettingsClient.hpp"
class QTimer;
namespace pane::shell {
// QML-facing per-monitor brightness backed by org.pane.Settings.Brightness.
// devices entries: {output, label, kind, internal}. The slider controls
// the selected output; the built-in panel is selected first when present.
// brightness is 0.0-1.0, or -1 while unknown. Slider writes are coalesced
// so dragging does not flood the daemon.
class BrightnessControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString selected READ selected NOTIFY selectedChanged)
    Q_PROPERTY(double brightness READ brightness NOTIFY brightnessChanged)
public:
    explicit BrightnessControl(QObject* parent = nullptr);
    QVariantList devices() const { return devices_; }
    QString selected() const { return selected_; }
    double brightness() const { return brightness_; }
    Q_INVOKABLE void select(const QString& output);
    Q_INVOKABLE void setBrightness(double value);
Q_SIGNALS:
    void devicesChanged();
    void selectedChanged();
    void brightnessChanged();
protected:
    void reload() override;
private:
    void readBrightness();
    void flush();
    QVariantList devices_;
    QString selected_;
    double brightness_{-1.0};
    double pending_{-1.0};
    QTimer* throttle_;
    // Runs for a short time after each write: values the daemon reports
    // meanwhile can still be from before the write, so they are not shown.
    QTimer* settle_;
};
}
