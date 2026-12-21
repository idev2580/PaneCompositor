// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "pane/shell/SettingsClient.hpp"

namespace pane::shell {
class LockControl final : public SettingsClient {
    Q_OBJECT
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
public:
    explicit LockControl(QObject* parent = nullptr);
    bool paused() const { return paused_; }
    bool enabled() const { return enabled_; }
    Q_INVOKABLE void setPaused(bool paused);
Q_SIGNALS:
    void changed();
private:
    void reload() override;
    bool paused_{false};
    bool enabled_{false};
};
}
