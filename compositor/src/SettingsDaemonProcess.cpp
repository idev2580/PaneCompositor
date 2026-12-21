// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SettingsDaemonProcess.hpp"

#include <cstdlib>
#include <cstring>

namespace pane {

SettingsDaemonProcess::SettingsDaemonProcess(Server& server) noexcept
	: ChildProcess{server, "Pane Settings Daemon",
		  "PANE_SETTINGS_DAEMON_EXECUTABLE", "pane-settings-daemon"} {}

std::unique_ptr<SettingsDaemonProcess> SettingsDaemonProcess::create(
	Server& server) {
	auto process = std::unique_ptr<SettingsDaemonProcess>{
		new SettingsDaemonProcess{server}};
	return process->initialize() ? std::move(process) : nullptr;
}

bool SettingsDaemonProcess::disabled() noexcept {
	const char* value = std::getenv("PANE_NO_SETTINGS_DAEMON");
	return value && (std::strcmp(value, "1") == 0 ||
		std::strcmp(value, "true") == 0 || std::strcmp(value, "yes") == 0);
}

} // namespace pane
