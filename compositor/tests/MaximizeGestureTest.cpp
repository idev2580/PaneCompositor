#include "pane/MaximizeGesture.hpp"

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
	pane::MaximizeGesture gesture;

	gesture.update(false, false);
	require(!gesture.armed(), "A drag away from the boundary must not arm");
	gesture.update(true, false);
	require(!gesture.armed(), "Window contact alone must not arm");
	gesture.update(true, true);
	require(gesture.armed(), "Touching the TopBar after window contact must arm");
	gesture.update(true, true);
	require(gesture.armed(), "Holding still inside the TopBar must keep the target armed");
	gesture.update(true, false);
	require(!gesture.armed(), "Leaving the TopBar must cancel");
	gesture.update(true, true);
	require(gesture.armed(), "Returning to the TopBar must arm without a speed condition");
	gesture.update(false, true);
	require(!gesture.armed(), "Pointer contact without window contact must not arm");
	gesture.update(true, true);
	gesture.reset();
	require(!gesture.armed(), "Drag cancellation must reset the target");
	gesture.update(false, false);
	gesture.update(true, true);
	require(gesture.armed(), "One motion event may satisfy both conditions");
	gesture.update(false, false);
	require(!gesture.armed(), "Leaving the output must not carry over an armed target");
	std::cout << "Maximize gesture checks passed\n";
}
