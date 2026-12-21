// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/SettingsClient.hpp"
namespace pane::shell {
// QML-facing battery state for the top bar, backed by
// org.pane.Settings.Battery (UPower's combined battery,
// docs/design/ControlPanel.md D43). present is false on machines without
// a battery; percentage is 0-100.
class BatteryControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool present READ present NOTIFY stateChanged)
    Q_PROPERTY(double percentage READ percentage NOTIFY stateChanged)
    Q_PROPERTY(bool showPercentage READ showPercentage NOTIFY showPercentageChanged)
public:
    explicit BatteryControl(QObject* parent = nullptr);
    bool present() const { return present_; }
    double percentage() const { return percentage_; }
    bool showPercentage() const { return showPercentage_; }
Q_SIGNALS:
    void stateChanged();
    void showPercentageChanged();
protected:
    void reload() override;
private Q_SLOTS:
    void reloadShowPercentage();
private:
    bool present_{false};
    double percentage_{0.0};
    bool showPercentage_{true};
};
}
