// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/DesktopExec.hpp"

#include <glib.h>

#include <string>
#include <vector>

namespace pane {
namespace {

// Applies freedesktop Desktop Entry field-code expansion for an argument
// without file/icon/name arguments: standalone field codes are dropped,
// embedded codes are removed, and "%%" collapses to "%".
bool expandFieldCodes(const std::string& arg, std::string& out) {
	out.clear();
	out.reserve(arg.size());
	bool sawStandaloneCode = false;
	for (std::size_t i = 0; i < arg.size(); ++i) {
		if (arg[i] == '%' && i + 1 < arg.size()) {
			const char code = arg[i + 1];
			++i;
			if (code == '%') {
				out.push_back('%');
				continue;
			}
			// Known Desktop Entry field codes (%f/%F/%u/%U/%d/%D/%n/%N/%i/%c/%k/%v/%m).
			switch (code) {
			case 'f':
			case 'F':
			case 'u':
			case 'U':
			case 'd':
			case 'D':
			case 'n':
			case 'N':
			case 'i':
			case 'c':
			case 'k':
			case 'v':
			case 'm':
				sawStandaloneCode = true;
				continue;
			default:
				out.push_back('%');
				out.push_back(code);
				continue;
			}
		}
		out.push_back(arg[i]);
	}
	return !(sawStandaloneCode && out.empty());
}

} // namespace

std::optional<std::vector<std::string>> parseDesktopExecLine(
	const std::string& execLine) {
	if (execLine.empty()) {
		return std::nullopt;
	}
	int argc = 0;
	char** argv = nullptr;
	GError* error = nullptr;
	if (!g_shell_parse_argv(execLine.c_str(), &argc, &argv, &error)) {
		if (error) {
			g_error_free(error);
		}
		return std::nullopt;
	}
	std::vector<std::string> result;
	result.reserve(static_cast<std::size_t>(argc));
	for (int i = 0; i < argc; ++i) {
		std::string expanded;
		if (expandFieldCodes(argv[i], expanded)) {
			result.push_back(std::move(expanded));
		}
	}
	g_strfreev(argv);
	if (result.empty() || result.front().empty()) {
		return std::nullopt;
	}
	return result;
}

std::optional<std::vector<std::string>> parseVirtualKeyboardDesktopFile(
	const std::string& desktopPath) {
	if (desktopPath.empty()) {
		return std::nullopt;
	}
	GKeyFile* keyFile = g_key_file_new();
	if (!keyFile) {
		return std::nullopt;
	}
	if (!g_key_file_load_from_file(
			keyFile, desktopPath.c_str(), G_KEY_FILE_NONE, nullptr)) {
		g_key_file_unref(keyFile);
		return std::nullopt;
	}
	const bool hidden = g_key_file_get_boolean(
		keyFile, G_KEY_FILE_DESKTOP_GROUP, G_KEY_FILE_DESKTOP_KEY_HIDDEN,
		nullptr);
	const bool virtualKeyboard = g_key_file_get_boolean(
		keyFile, G_KEY_FILE_DESKTOP_GROUP, "X-KDE-Wayland-VirtualKeyboard",
		nullptr);
	if (hidden || !virtualKeyboard) {
		g_key_file_unref(keyFile);
		return std::nullopt;
	}
	char* execValue = g_key_file_get_string(
		keyFile, G_KEY_FILE_DESKTOP_GROUP, G_KEY_FILE_DESKTOP_KEY_EXEC,
		nullptr);
	g_key_file_unref(keyFile);
	if (!execValue) {
		return std::nullopt;
	}
	std::string execLine{execValue};
	g_free(execValue);
	return parseDesktopExecLine(execLine);
}

} // namespace pane
