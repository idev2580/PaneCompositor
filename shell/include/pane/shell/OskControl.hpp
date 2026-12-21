// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/SettingsClient.hpp"

namespace pane::shell {

// QML-facing on-screen keyboard control backed by org.pane.Settings.Inputs.
// Tapping the main control panel tile toggles enabled <-> disabled, while the
// detail page lets the user pick any of the four modes:
// "disabled", "auto", "enabled", "pinned".
class OskControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode NOTIFY stateChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY stateChanged)
    Q_PROPERTY(bool hasPhysicalKeyboard READ hasPhysicalKeyboard NOTIFY stateChanged)
public:
    explicit OskControl(QObject* parent = nullptr);

    bool available() const { return available_; }
    QString mode() const { return mode_; }
    bool enabled() const { return mode_ != QStringLiteral("disabled"); }
    bool hasPhysicalKeyboard() const { return hasPhysicalKeyboard_; }

    Q_INVOKABLE void setMode(const QString& mode);
    Q_INVOKABLE void toggleEnabled(bool value);

Q_SIGNALS:
    void stateChanged();

protected:
    void reload() override;

private:
    bool available_{false};
    QString mode_{QStringLiteral("auto")};
    bool hasPhysicalKeyboard_{false};
};

} // namespace pane::shell
