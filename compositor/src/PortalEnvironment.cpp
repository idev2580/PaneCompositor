// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/PortalEnvironment.hpp"

#include "pane/Wlroots.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <spawn.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char** environ;

namespace pane {
namespace {

bool runHelper(const std::vector<std::string>& args) {
	if (args.empty()) {
		return false;
	}
	std::vector<char*> argv;
	argv.reserve(args.size() + 1);
	for (const std::string& arg : args) {
		argv.push_back(const_cast<char*>(arg.c_str()));
	}
	argv.push_back(nullptr);

	pid_t pid = -1;
	const int rc =
		posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ);
	if (rc != 0) {
		wlr_log(WLR_DEBUG, "Could not launch %s: %s", argv[0],
			std::strerror(rc));
		return false;
	}
	int status = 0;
	while (::waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR) {
			return false;
		}
	}
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool envTruthy(const char* name) {
	const char* value = std::getenv(name);
	return value && *value != '\0' && std::strcmp(value, "0") != 0;
}

} // namespace

void PortalEnvironment::configure(bool hasSession) {
	const char* launcher = std::getenv("PANE_SESSION_LAUNCHER");
	const bool managed = hasSession && launcher &&
		std::to_string(::getppid()) == launcher;
	::unsetenv("PANE_SESSION_LAUNCHER");
	::setenv("XDG_SESSION_TYPE", "wayland", 1);
	const char* desktop = std::getenv("XDG_CURRENT_DESKTOP");
	if (hasSession || !desktop || *desktop == '\0') {
		::setenv("XDG_CURRENT_DESKTOP", "Pane", 1);
	}
	if (!hasSession && !envTruthy("PANE_PORTAL_SYNC_ENV")) {
		return;
	}

	std::vector<std::string> vars = {
		"WAYLAND_DISPLAY",
		"XDG_CURRENT_DESKTOP",
		"XDG_SESSION_TYPE",
	};
	if (managed) {
		vars.insert(vars.end(), {"XDG_SESSION_DESKTOP", "QT_LINUX_ACCESSIBILITY_ALWAYS_ON",
			"QT_ACCESSIBILITY", "ACCESSIBILITY_ENABLED", "GTK_A11Y"});
	}
	if (const char* display = std::getenv("DISPLAY"); display && *display) {
		vars.emplace_back("DISPLAY");
	}

	std::vector<std::string> dbusCmd = {
		"dbus-update-activation-environment",
		"--systemd",
	};
	dbusCmd.insert(dbusCmd.end(), vars.begin(), vars.end());
	if (!runHelper(dbusCmd)) {
		std::vector<std::string> systemdCmd = {
			"systemctl", "--user", "import-environment",
		};
		systemdCmd.insert(systemdCmd.end(), vars.begin(), vars.end());
		if (!runHelper(systemdCmd)) {
			wlr_log(WLR_ERROR, "Failed to import the Pane session environment");
			return;
		}
	}
	wlr_log(WLR_INFO, "Updated activation environment for portals");
	if (managed) {
		wlr_log(WLR_INFO, "Starting pane-session.target");
		if (!runHelper({"systemctl", "--user", "start", "pane-session.target"})) {
			wlr_log(WLR_ERROR, "Failed to start pane-session.target; "
				"desktop portals may be unavailable");
		} else {
			wlr_log(WLR_INFO, "Pane graphical session active");
		}
	}
}

} // namespace pane
