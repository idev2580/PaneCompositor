// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "../ButtonPress.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void require(bool ok, const char* message) {
	if (ok) return;
	std::cerr << message << '\n';
	std::exit(EXIT_FAILURE);
}
}

int main() {
	pane::ButtonPress press;
	using Result = pane::ButtonPress::Result;
	const auto start = [&] { return press.start(3, 10, 20, 100, true, 500, 5); };
	const auto up = [&](std::uint32_t time) { return press.release(3, 10, 20, time, true); };
	require(!press.active() && up(150) == Result::None, "unmatched release");
	require(!press.start(3, 10, 20, 100, false) && up(150) == Result::None, "outside start");
	require(start() && press.active() && press.move(3, 12, 24, true), "small motion");
	require(press.expiry(599) == Result::None && press.active(), "early timer");
	require(up(599) == Result::Left && !press.active(), "short touch");
	require(up(600) == Result::None && press.expiry(700) == Result::None, "duplicate left");
	require(start() && press.expiry(600) == Result::Right && !press.active(), "on-time timer");
	require(press.expiry(601) == Result::None && up(602) == Result::None, "duplicate right");
	require(start() && up(600) == Result::Right, "threshold without timer");
	require(start() && up(601) == Result::Right, "late timer");
	require(start() && !press.move(3, 13, 24, true) && up(150) == Result::None, "distance boundary");
	require(start() && !press.move(3, 10, 20, false) && up(150) == Result::None, "re-entry");
	require(start() && press.release(3, 15, 20, 700, true) == Result::None, "drag on release");
	require(start() && press.release(3, 10, 20, 700, false) == Result::None, "outside release");
	require(start() && !press.start(4, 10, 20, 101, true) && up(110) == Result::None,
		"second finger");
	require(start() && !press.move(4, 10, 20, true) && up(110) == Result::None, "foreign motion");
	require(start() && press.release(4, 10, 20, 110, true) == Result::None
		&& up(111) == Result::None, "foreign release");
	require(start(), "restart");
	press.cancel();
	require(press.expiry(600) == Result::None && up(601) == Result::None, "cancel");
	require(press.start(3, 10, 20, UINT32_MAX - 99, true) && up(699) == Result::Left,
		"wrap before threshold");
	require(press.start(3, 10, 20, UINT32_MAX - 99, true) && up(700) == Result::Right,
		"wrap at threshold");
}
