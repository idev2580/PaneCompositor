#pragma once

#include <ctime>
#include <filesystem>
#include <string>
#include <string_view>

namespace pane {

// Where a full-screen screenshot is saved. Follows the KDE Spectacle
// defaults: <Pictures>/Screenshots/Screenshot_<yyyy><MM><dd>_<hh><mm><ss>.png.
// Pure functions without wlroots calls, so they unit-test alone.
namespace screenshot_path {

// The Pictures folder: XDG_PICTURES_DIR from the xdg-user-dirs file
// contents `userDirs` (the text of $XDG_CONFIG_HOME/user-dirs.dirs), or
// <home>/Pictures when the file does not name one. A value of "$HOME/"
// (the folder disabled) also falls back to <home>/Pictures.
[[nodiscard]] std::filesystem::path picturesDirectory(
	const std::filesystem::path& home, std::string_view userDirs);

// "Screenshot_<yyyy><MM><dd>_<hh><mm><ss>" plus `suffix` and ".png".
[[nodiscard]] std::string fileName(
	const std::tm& localTime, std::string_view suffix = {});

// <directory>/<fileName(localTime)>, or with "_1", "_2", ... appended
// when that name is taken, so an existing file is never overwritten.
// Returns an empty path when no free name is found.
[[nodiscard]] std::filesystem::path unusedFile(
	const std::filesystem::path& directory, const std::tm& localTime);

} // namespace screenshot_path

} // namespace pane
