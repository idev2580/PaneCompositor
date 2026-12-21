// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ScreenshotPath.hpp"

#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <pwd.h>
#include <sstream>
#include <unistd.h>

namespace pane::screenshot_path {

namespace {

void skipBlanks(std::string_view& text) {
	while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
		text.remove_prefix(1);
	}
}

bool consume(std::string_view& text, std::string_view prefix) {
	if (text.substr(0, prefix.size()) != prefix) {
		return false;
	}
	text.remove_prefix(prefix.size());
	return true;
}

// One line of user-dirs.dirs, read like xdg-user-dir-lookup.c of
// xdg-user-dirs: blanks, XDG_PICTURES_DIR, blanks, '=', blanks, '"', then
// "$HOME/" or '/', then the value up to the next unescaped '"' with
// "\x" read as "x"; anything after the closing quote is ignored.
bool parsePicturesLine(std::string_view line,
	const std::filesystem::path& home, std::filesystem::path& result) {
	skipBlanks(line);
	if (!consume(line, "XDG_PICTURES_DIR")) {
		return false;
	}
	skipBlanks(line);
	if (!consume(line, "=")) {
		return false;
	}
	skipBlanks(line);
	if (!consume(line, "\"")) {
		return false;
	}
	const bool relative = consume(line, "$HOME/");
	if (!relative && (line.empty() || line.front() != '/')) {
		return false;
	}
	std::string value;
	while (!line.empty() && line.front() != '"') {
		if (line.front() == '\\' && line.size() > 1) {
			line.remove_prefix(1);
		}
		value += line.front();
		line.remove_prefix(1);
	}
	if (!relative) {
		result = std::filesystem::path{value};
		return true;
	}
	if (value.empty()) {
		// "$HOME/" means the folder is disabled.
		return false;
	}
	result = home / value;
	return true;
}

} // namespace

std::filesystem::path picturesDirectory(
	const std::filesystem::path& home, std::string_view userDirs) {
	std::filesystem::path found;
	std::istringstream lines{std::string{userDirs}};
	std::string line;
	while (std::getline(lines, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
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

std::filesystem::path reserveFile(const std::filesystem::path& directory,
	const std::tm& localTime, std::error_code& error) {
	constexpr int maximumSuffix = 999;
	error.clear();
	for (int index = 0; index <= maximumSuffix; ++index) {
		const std::string suffix =
			index == 0 ? std::string{} : "_" + std::to_string(index);
		const auto candidate = directory / fileName(localTime, suffix);
		// O_EXCL also refuses a dangling symlink at that name.
		const int fd = ::open(candidate.c_str(),
			O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
		if (fd >= 0) {
			::close(fd);
			return candidate;
		}
		if (errno != EEXIST) {
			error = std::error_code{errno, std::generic_category()};
			return {};
		}
	}
	error = std::make_error_code(std::errc::file_exists);
	return {};
}

std::filesystem::path homeDirectory() {
	if (const char* home = std::getenv("HOME"); home && *home == '/') {
		return home;
	}
	if (const passwd* entry = ::getpwuid(::getuid());
		entry && entry->pw_dir && *entry->pw_dir == '/') {
		return entry->pw_dir;
	}
	return {};
}

std::string readUserDirs(const std::filesystem::path& home) {
	std::filesystem::path configHome = home / ".config";
	if (const char* value = std::getenv("XDG_CONFIG_HOME");
		value && *value == '/') {
		configHome = value;
	}
	std::ifstream file{configHome / "user-dirs.dirs"};
	if (!file) {
		return {};
	}
	return std::string{std::istreambuf_iterator<char>{file},
		std::istreambuf_iterator<char>{}};
}

} // namespace pane::screenshot_path
