// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/CursorShapeFallbacks.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}
}

int main() {
	const std::vector<std::string> corner =
		pane::cursorShapeCandidates("nw-resize");
	require(corner.size() == 4, "A corner resize must offer four names");
	require(corner[0] == "nw-resize", "The blessed name must come first");
	require(corner[1] == "nwse-resize", "The axis twin must come second");
	require(corner[2] == "top_left_corner", "The X11 core name must follow");
	require(corner[3] == "fd_double_arrow",
		"The double arrow must close the chain");

	const std::vector<std::string> edge =
		pane::cursorShapeCandidates("e-resize");
	require(edge == std::vector<std::string>{"e-resize", "ew-resize",
				"col-resize", "right_side", "sb_h_double_arrow"},
		"An edge resize must walk axis, splitter, side, arrows");

	const std::vector<std::string> axis =
		pane::cursorShapeCandidates("ns-resize");
	require(!axis.empty() && axis.front() == "ns-resize",
		"An axis resize must keep its own name first");

	require(pane::cursorShapeCandidates("text") ==
			std::vector<std::string>{"text"},
		"Shapes without resize aliases must pass through alone");
	require(pane::cursorShapeCandidates("bogus") ==
			std::vector<std::string>{"bogus"},
		"Unknown names must pass through alone");
	require(pane::cursorShapeCandidates(nullptr).empty(),
		"A null shape must yield no candidates");
	std::cout << "Cursor shape fallback checks passed\n";
	return EXIT_SUCCESS;
}
