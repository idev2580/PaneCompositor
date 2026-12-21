// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace pane {

// Parses a freedesktop Desktop Entry `Exec=` value using GLib's
// g_shell_parse_argv and strips Desktop Entry field codes (%f, %F, %u, %U,
// %i, %c, %k, etc.; %% becomes literal %). Returns nullopt on syntax error
// or empty command.
[[nodiscard]] std::optional<std::vector<std::string>> parseDesktopExecLine(
	const std::string& execLine);

// Loads a .desktop file using GLib's GKeyFile, verifies it is not Hidden and
// declares X-KDE-Wayland-VirtualKeyboard=true, and returns its parsed Exec
// argv. Returns nullopt if invalid or not a Wayland virtual keyboard entry.
[[nodiscard]] std::optional<std::vector<std::string>>
parseVirtualKeyboardDesktopFile(const std::string& desktopPath);

} // namespace pane
