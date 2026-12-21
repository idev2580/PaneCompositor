// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchPressRing.hpp"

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
	pane::TouchPressRing ring;
	double lx = 0.0, ly = 0.0;
	std::int32_t seatId = -1;
	require(!ring.lookup(7, clientAt(1), lx, ly, seatId),
		"An empty ring must miss every serial");

	ring.remember(7, clientAt(1), 3, 100.5, 200.5);
	require(ring.lookup(7, clientAt(1), lx, ly, seatId),
		"A remembered press must hit for its serial and client");
	require(lx == 100.5 && ly == 200.5 && seatId == 3,
		"A hit must return the stored finger position and point");
	require(!ring.lookup(7, clientAt(2), lx, ly, seatId),
		"Another client must not reuse a foreign serial");
	require(!ring.lookup(8, clientAt(1), lx, ly, seatId),
		"Another serial must miss");

	ring.remember(0, clientAt(1), 4, 1.0, 1.0);
	require(!ring.lookup(0, clientAt(1), lx, ly, seatId),
		"Serial 0 must never be stored or matched");
	ring.remember(9, nullptr, 5, 1.0, 1.0);
	require(!ring.lookup(9, nullptr, lx, ly, seatId),
		"A null client must never be stored or matched");

	for (std::uint32_t serial = 100; serial < 100 + pane::TouchPressRing::capacity;
			++serial) {
		ring.remember(serial, clientAt(9), 0, 0.0, 0.0);
	}
	require(!ring.lookup(7, clientAt(1), lx, ly, seatId),
		"Old presses must age out of the ring");
	require(ring.lookup(100 + pane::TouchPressRing::capacity - 1, clientAt(9),
				lx, ly, seatId),
		"The newest press must survive a full ring");
	std::cout << "Touch press ring checks passed\n";
	return EXIT_SUCCESS;
}
