// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/ChildProcess.hpp"

#include <memory>

namespace pane {

class Server;

// The settings daemon is started with the compositor by default and stopped
// when the compositor exits. Set PANE_NO_SETTINGS_DAEMON=1 to opt out.
class SettingsDaemonProcess final : public ChildProcess {
public:
	static std::unique_ptr<SettingsDaemonProcess> create(Server& server);
	[[nodiscard]] static bool disabled() noexcept;

private:
	explicit SettingsDaemonProcess(Server& server) noexcept;
};

} // namespace pane
