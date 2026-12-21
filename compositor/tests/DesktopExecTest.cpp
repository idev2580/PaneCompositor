// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/DesktopExec.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

void testParseSimpleAndQuotedArgs() {
	const auto parsed = pane::parseDesktopExecLine(
		"/usr/libexec/ibus/ibus-ui-gtk3 --enable-wayland-im "
		"--daemon-args \"--xim --panel disable\"");
	assert(parsed.has_value());
	const std::vector<std::string> expected{
		"/usr/libexec/ibus/ibus-ui-gtk3",
		"--enable-wayland-im",
		"--daemon-args",
		"--xim --panel disable",
	};
	assert(*parsed == expected);
}

void testFieldCodesRemovedAndPercentEscaped() {
	const auto parsed = pane::parseDesktopExecLine(
		"/usr/bin/fcitx5 --label=100%% %U %f --keep");
	assert(parsed.has_value());
	const std::vector<std::string> expected{
		"/usr/bin/fcitx5",
		"--label=100%",
		"--keep",
	};
	assert(*parsed == expected);
}

void testInvalidExecLines() {
	assert(!pane::parseDesktopExecLine("").has_value());
	assert(!pane::parseDesktopExecLine("/usr/bin/fcitx5 \"unterminated")
				.has_value());
}

void testDesktopFileValidation() {
	const auto dir = std::filesystem::current_path() / "desktop-exec-test-tmp";
	std::filesystem::create_directories(dir);

	const auto valid = dir / "fcitx.desktop";
	{
		std::ofstream out{valid};
		out << "[Desktop Entry]\n"
			   "Type=Application\n"
			   "Name=Fcitx 5\n"
			   "Exec=/usr/bin/fcitx5 --replace %U\n"
			   "X-KDE-Wayland-VirtualKeyboard=true\n";
	}
	const auto validArgs = pane::parseVirtualKeyboardDesktopFile(valid.string());
	assert(validArgs.has_value());
	assert((*validArgs == std::vector<std::string>{"/usr/bin/fcitx5", "--replace"}));

	const auto notVk = dir / "regular.desktop";
	{
		std::ofstream out{notVk};
		out << "[Desktop Entry]\n"
			   "Type=Application\n"
			   "Name=Regular App\n"
			   "Exec=/usr/bin/app\n";
	}
	assert(!pane::parseVirtualKeyboardDesktopFile(notVk.string()).has_value());

	const auto hidden = dir / "hidden.desktop";
	{
		std::ofstream out{hidden};
		out << "[Desktop Entry]\n"
			   "Type=Application\n"
			   "Name=Hidden\n"
			   "Exec=/usr/bin/app\n"
			   "Hidden=true\n"
			   "X-KDE-Wayland-VirtualKeyboard=true\n";
	}
	assert(!pane::parseVirtualKeyboardDesktopFile(hidden.string()).has_value());

	std::filesystem::remove_all(dir);
}

} // namespace

int main() {
	testParseSimpleAndQuotedArgs();
	testFieldCodesRemovedAndPercentEscaped();
	testInvalidExecLines();
	testDesktopFileValidation();
	return 0;
}
