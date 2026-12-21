// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <ctime>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace pane {

// Where a full-screen screenshot is saved. Follows the KDE Spectacle
// defaults: <Pictures>/Screenshots/Screenshot_<yyyy><MM><dd>_<hh><mm><ss>.png.
namespace screenshot_path {

// The Pictures folder: XDG_PICTURES_DIR from the xdg-user-dirs file
// contents `userDirs` (the text of user-dirs.dirs), read the way the
// xdg-user-dirs reference lookup does, or <home>/Pictures when the file
// does not name one. A value of "$HOME/" (the folder disabled) also falls
// back to <home>/Pictures. Pure, so it unit-tests alone.
[[nodiscard]] std::filesystem::path picturesDirectory(
	const std::filesystem::path& home, std::string_view userDirs);

// "Screenshot_<yyyy><MM><dd>_<hh><mm><ss>" plus `suffix` and ".png".
[[nodiscard]] std::string fileName(
	const std::tm& localTime, std::string_view suffix = {});

// Creates an empty <directory>/<fileName(localTime)>, or the first free
// name with "_1", "_2", ... appended, with O_CREAT|O_EXCL so an existing
// file is never reused or overwritten and the name stays ours until grim
// writes it. Returns an empty path and sets `error` when none is created.
[[nodiscard]] std::filesystem::path reserveFile(
	const std::filesystem::path& directory, const std::tm& localTime,
	std::error_code& error);

// $HOME when it is absolute, else the home in the password database,
// else an empty path.
[[nodiscard]] std::filesystem::path homeDirectory();

// The text of $XDG_CONFIG_HOME/user-dirs.dirs (<home>/.config when
// XDG_CONFIG_HOME is unset or relative, as the XDG Base Directory
// specification says), or an empty string when it cannot be read.
[[nodiscard]] std::string readUserDirs(const std::filesystem::path& home);

} // namespace screenshot_path

} // namespace pane
