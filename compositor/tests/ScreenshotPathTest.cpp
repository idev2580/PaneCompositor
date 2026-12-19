#include "pane/ScreenshotPath.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <unistd.h>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}

std::tm sampleTime() {
	std::tm time{};
	time.tm_year = 2026 - 1900;
	time.tm_mon = 11;
	time.tm_mday = 20;
	time.tm_hour = 5;
	time.tm_min = 7;
	time.tm_sec = 9;
	return time;
}
}

int main() {
	namespace sp = pane::screenshot_path;
	const std::filesystem::path home{"/home/tester"};

	require(sp::picturesDirectory(home, "") == "/home/tester/Pictures",
		"No user-dirs file must fall back to ~/Pictures");
	require(sp::picturesDirectory(home,
				"# comment\nXDG_DESKTOP_DIR=\"$HOME/Desktop\"\n"
				"XDG_PICTURES_DIR=\"$HOME/Bilder\"\n") ==
			"/home/tester/Bilder",
		"A $HOME-relative XDG_PICTURES_DIR must be used");
	require(sp::picturesDirectory(home,
				"XDG_PICTURES_DIR=\"/data/pics\"\n") == "/data/pics",
		"An absolute XDG_PICTURES_DIR must be used");
	require(sp::picturesDirectory(home, "XDG_PICTURES_DIR=\"$HOME/\"\n") ==
			"/home/tester/Pictures",
		"A disabled ($HOME/) folder must fall back to ~/Pictures");
	require(sp::picturesDirectory(home, "XDG_PICTURES_DIR=\"relative\"\n") ==
			"/home/tester/Pictures",
		"A relative value must be ignored");
	require(sp::picturesDirectory(home,
				"XDG_PICTURES_DIR=\"$HOME/사진\"\r\n") ==
			"/home/tester/사진",
		"A CRLF line and a non-ASCII folder must be read");

	require(sp::fileName(sampleTime()) == "Screenshot_20261220_050709.png",
		"The file name must follow Screenshot_<yyyy><MM><dd>_<hh><mm><ss>");
	require(sp::fileName(sampleTime(), "_2") ==
			"Screenshot_20261220_050709_2.png",
		"A suffix must go before the extension");

	char pattern[] = "/tmp/pane-screenshot-test-XXXXXX";
	const char* made = ::mkdtemp(pattern);
	require(made != nullptr, "mkdtemp failed");
	const std::filesystem::path directory{made};
	require(sp::unusedFile(directory, sampleTime()) ==
			directory / "Screenshot_20261220_050709.png",
		"A free name must be used as is");
	std::ofstream{directory / "Screenshot_20261220_050709.png"} << 'x';
	require(sp::unusedFile(directory, sampleTime()) ==
			directory / "Screenshot_20261220_050709_1.png",
		"A taken name must get the _1 suffix");
	std::ofstream{directory / "Screenshot_20261220_050709_1.png"} << 'x';
	require(sp::unusedFile(directory, sampleTime()) ==
			directory / "Screenshot_20261220_050709_2.png",
		"Taken suffixes must be skipped");
	std::filesystem::remove_all(directory);
	return EXIT_SUCCESS;
}
