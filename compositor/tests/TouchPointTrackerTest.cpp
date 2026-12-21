// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchPointTracker.hpp"

#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}

wlr_seat_client* clientAt(std::uintptr_t address) {
	return reinterpret_cast<wlr_seat_client*>(address);
}
}

int main() {
	pane::TouchPointTracker tracker;
	double lx = 0.0, ly = 0.0;
	require(!tracker.lookup(3, lx, ly), "An empty tracker must miss");
	std::int32_t seatId = -1;
	wlr_seat_client* client = nullptr;
	require(!tracker.sole(seatId, client, lx, ly),
		"An empty tracker has no sole point");

	tracker.note(3, clientAt(1), 100.5, 200.5);
	require(tracker.lookup(3, lx, ly), "A noted point must be found");
	require(lx == 100.5 && ly == 200.5, "Lookup must return live position");
	require(tracker.sole(seatId, client, lx, ly),
		"One point must report as sole");
	require(seatId == 3 && client == clientAt(1),
		"Sole must return the identity and owner");

	tracker.note(3, clientAt(1), 110.0, 210.0);
	require(tracker.lookup(3, lx, ly), "Motion must update the position");
	require(lx == 110.0 && ly == 210.0, "Position must track the finger");

	tracker.note(4, clientAt(1), 0.0, 0.0);
	require(!tracker.sole(seatId, client, lx, ly),
		"Two points must not report as sole");
	tracker.forget(4);
	require(tracker.sole(seatId, client, lx, ly),
		"Lifting one finger must restore sole");
	tracker.forget(3);
	require(tracker.size() == 0, "Forgetting all must empty the tracker");
	tracker.forget(99);
	require(tracker.size() == 0, "Forgetting unknown must stay empty");
	std::cout << "Touch point tracker checks passed\n";
	return EXIT_SUCCESS;
}
