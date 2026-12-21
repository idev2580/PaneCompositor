// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QString>
namespace pane::shell {
// Starts the settings application (pane-settings) for the gear button of
// the quick controls (docs/design/ControlPanel.md D50). Looked up like the
// compositor looks up its children: PANE_SETTINGS_EXECUTABLE, then the
// pane-settings next to pane-shell, then PATH.
class SettingsLauncher final : public QObject {
    Q_OBJECT
public:
    explicit SettingsLauncher(QObject* parent = nullptr) : QObject{parent} {}
    static QString executable();
    Q_INVOKABLE bool open();
};
} // namespace pane::shell
