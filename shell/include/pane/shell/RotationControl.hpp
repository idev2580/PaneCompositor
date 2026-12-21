// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/SettingsClient.hpp"
namespace pane::shell {
// QML-facing auto-rotate toggle for the built-in panel, backed by the
// existing org.pane.Settings.Display API: the daemon marks the built-in
// output with GetOutput()["internal"], and auto_rotate is switched with
// ApplyOutput (docs/design/ControlPanel.md D2). available is false when
// no built-in panel is connected.
class RotationControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool autoRotate READ autoRotate NOTIFY stateChanged)
    Q_PROPERTY(QString output READ output NOTIFY stateChanged)
public:
    explicit RotationControl(QObject* parent = nullptr);
    bool available() const { return !output_.isEmpty(); }
    bool autoRotate() const { return autoRotate_; }
    QString output() const { return output_; }
    Q_INVOKABLE void setAutoRotate(bool enabled);
Q_SIGNALS:
    void stateChanged();
protected:
    void reload() override;
private:
    QString output_;
    bool autoRotate_{false};
};
}
