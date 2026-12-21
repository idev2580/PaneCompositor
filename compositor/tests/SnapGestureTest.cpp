// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SnapGesture.hpp"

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
	using pane::SnapTarget;
	pane::SnapGesture gesture;

	require(!gesture.armed(), "A new gesture must not be armed");
	gesture.update(SnapTarget::None);
	require(!gesture.armed(), "A drag away from every zone must not arm");
	gesture.update(SnapTarget::Maximize);
	require(gesture.target() == SnapTarget::Maximize,
		"Entering the top zone must arm maximize");
	gesture.update(SnapTarget::Maximize);
	require(gesture.target() == SnapTarget::Maximize,
		"Holding still inside the zone must keep the target armed");
	gesture.update(SnapTarget::None);
	require(!gesture.armed(), "Leaving the zone must cancel");
	gesture.update(SnapTarget::LeftHalf);
	require(gesture.target() == SnapTarget::LeftHalf,
		"Entering the left zone must arm the left half");
	gesture.update(SnapTarget::RightHalf);
	require(gesture.target() == SnapTarget::RightHalf,
		"Moving into another zone must switch the target");
	gesture.reset();
	require(!gesture.armed(), "Drag cancellation must reset the target");

	// A restore drag: the zone the finger is in once the restored window
	// follows it does not count until the finger leaves it.
	gesture.reset();
	gesture.ignoreStartZone();
	gesture.disarm();
	gesture.update(SnapTarget::Maximize);
	require(!gesture.armed(),
		"Releasing a just-restored window in the top band must not re-maximize");
	gesture.update(SnapTarget::Maximize);
	require(!gesture.armed(), "Staying in the ignored zone must not arm");
	gesture.update(SnapTarget::None);
	gesture.update(SnapTarget::Maximize);
	require(gesture.target() == SnapTarget::Maximize,
		"Coming back to the zone after leaving it must arm");

	gesture.reset();
	gesture.ignoreStartZone();
	gesture.update(SnapTarget::Maximize);
	gesture.update(SnapTarget::LeftHalf);
	require(gesture.target() == SnapTarget::LeftHalf,
		"Another zone counts without leaving the ignored one first");

	gesture.reset();
	gesture.ignoreStartZone();
	gesture.update(SnapTarget::None);
	gesture.update(SnapTarget::Maximize);
	require(gesture.target() == SnapTarget::Maximize,
		"A restore that starts outside every zone ignores nothing");

	gesture.reset();
	gesture.update(SnapTarget::Maximize);
	require(gesture.target() == SnapTarget::Maximize,
		"An ordinary drag into the top band still arms at once");

	std::cout << "Snap gesture checks passed\n";
}
