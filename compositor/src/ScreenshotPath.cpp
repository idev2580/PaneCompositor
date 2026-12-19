#include "pane/ScreenshotPath.hpp"

#include <cstdio>
#include <sstream>
#include <system_error>

namespace pane::screenshot_path {

namespace {

// One line of user-dirs.dirs: XDG_PICTURES_DIR="$HOME/Pictures" or an
// absolute path in quotes (xdg-user-dirs format). Returns false for any
// other line.
bool parsePicturesLine(std::string_view line,
	const std::filesystem::path& home, std::filesystem::path& result) {
	constexpr std::string_view key = "XDG_PICTURES_DIR=";
	while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
		line.remove_prefix(1);
	}
	if (line.substr(0, key.size()) != key) {
		return false;
	}
	line.remove_prefix(key.size());
	while (!line.empty() &&
		(line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) {
		line.remove_suffix(1);
	}
	if (line.size() < 2 || line.front() != '"' || line.back() != '"') {
		return false;
	}
	line = line.substr(1, line.size() - 2);
	constexpr std::string_view homePrefix = "$HOME";
	if (line.substr(0, homePrefix.size()) == homePrefix) {
		std::string_view rest = line.substr(homePrefix.size());
		if (!rest.empty() && rest.front() != '/') {
			return false;
		}
		while (!rest.empty() && rest.front() == '/') {
			rest.remove_prefix(1);
		}
		if (rest.empty()) {
			// "$HOME/" means the folder is disabled.
			return false;
		}
		result = home / std::string{rest};
		return true;
	}
	if (!line.empty() && line.front() == '/') {
		result = std::filesystem::path{std::string{line}};
		return true;
	}
	return false;
}

} // namespace

std::filesystem::path picturesDirectory(
	const std::filesystem::path& home, std::string_view userDirs) {
	std::filesystem::path found;
	std::istringstream lines{std::string{userDirs}};
	std::string line;
	while (std::getline(lines, line)) {
		std::filesystem::path candidate;
		if (parsePicturesLine(line, home, candidate)) {
			found = candidate;
		}
	}
	if (found.empty()) {
		return home / "Pictures";
	}
	return found;
}

std::string fileName(const std::tm& localTime, std::string_view suffix) {
	char stamp[32]{};
	if (std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", &localTime) ==
		0) {
		stamp[0] = '\0';
	}
	std::string name = "Screenshot_";
	name += stamp;
	name += suffix;
	name += ".png";
	return name;
}

std::filesystem::path unusedFile(
	const std::filesystem::path& directory, const std::tm& localTime) {
	constexpr int maximumSuffix = 999;
	for (int index = 0; index <= maximumSuffix; ++index) {
		const std::string suffix =
			index == 0 ? std::string{} : "_" + std::to_string(index);
		const auto candidate = directory / fileName(localTime, suffix);
		// symlink_status: a dangling symlink also counts as taken.
		std::error_code error;
		const auto status = std::filesystem::symlink_status(candidate, error);
		if (status.type() == std::filesystem::file_type::not_found) {
			return candidate;
		}
	}
	return {};
}

} // namespace pane::screenshot_path
