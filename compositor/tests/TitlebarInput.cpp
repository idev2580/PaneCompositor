// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TitlebarInput.hpp"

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
	using Bar = pane::XwaylandTitleBar;
	using Part = Bar::Part;
	using Contact = pane::TitlebarInput::Contact;
	// Opaque identities only, as in TouchPointTrackerTest.
	const auto* view = reinterpret_cast<const pane::XwaylandView*>(1);
	const auto* other = reinterpret_cast<const pane::XwaylandView*>(2);
	const Contact finger{reinterpret_cast<const pane::Touch*>(1), 7};
	const Contact second{reinterpret_cast<const pane::Touch*>(2), 7};
	pane::TitlebarInput input;
	const auto hit = [](double x) { return Bar::partAt(Bar::minimumWidth, x, 20); };
	double x = Bar::buttonWidth;
	for (const auto button : {Part::Minimize, Part::Maximize, Part::Close}) {
		require(hit(x) == button && hit(x - 1) != button, "button boundary");
		const auto start = [&] {
			input.down(finger);
			input.press(finger, view, hit(x), x, 20, 100);
		};
		const auto up = [&](std::uint32_t time = 150) {
			const bool clicked = input.release(finger, view, hit(x), x, 20, time);
			input.end(finger);
			return clicked;
		};
		start();
		input.move(finger, view, hit(x + 1), x + 1, 20);
		require(up(899) && !up(899), "short tap must run exactly once");
		start();
		require(!up(900), "threshold must not run a left action");
		start();
		require(!up(2000), "long touch must not run a left action");
		start();
		input.move(finger, view, hit(x - 1), x - 1, 20);
		input.move(finger, view, hit(x), x, 20);
		require(!up(), "leave and return");
		start();
		input.move(finger, view, hit(x + 10), x + 10, 20);
		require(!up(), "drag inside same button");
		start();
		input.end(finger);
		require(!up(), "cancel");
		start();
		input.forgetView(view);
		require(!up(), "hidden or destroyed view");
		start();
		input.forgetDevice(finger.device);
		require(!up(), "device removal");
		start();
		require(!input.release(finger, other, button, x, 20, 110), "other window");
		input.end(finger);
		input.down(finger);
		input.press(finger, view, hit(x - 1), x - 1, 20, 100);
		require(!up(), "started in drag area or adjacent button");
		start();
		input.down(second);
		input.end(second);
		require(!up(), "second device, same contact id");
		input.down(second);
		start();
		input.end(second);
		require(!up(), "another contact was already down");
		start();
		input.down({finger.device, 8});
		input.end({finger.device, 8});
		require(!up(), "two fingers on one device");
		start();
		require(up(), "next tap after cancellation");
		x += Bar::buttonWidth;
	}
}
