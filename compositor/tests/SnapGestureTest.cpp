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

	std::cout << "Snap gesture checks passed\n";
}
