// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/RemoteInputPolicy.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

void expect(bool condition, const char* message) {
	if (!condition) {
		std::cerr << "FAIL: " << message << '\n';
		std::exit(1);
	}
}

} // namespace

int main() {
	using namespace pane;
	expect(remote_input::sanitizeDeviceMask(0xFFU) == RemoteDeviceType::All,
		"sanitizeDeviceMask strips unknown bits");
	expect(remote_input::sanitizeDeviceMask(
			   RemoteDeviceType::Keyboard | RemoteDeviceType::Pointer) == 3U,
		"sanitizeDeviceMask preserves keyboard|pointer");
	expect(remote_input::sanitizeDeviceMask(0U) == 0U,
		"sanitizeDeviceMask keeps zero");

	double lx = 0.0;
	double ly = 0.0;
	expect(remote_input::resolveOutputPoint(
			   200.0, 150.0, 1920, 0, 1920, 1080, lx, ly),
		"resolveOutputPoint succeeds for valid output");
	expect(std::abs(lx - 2120.0) < 0.001 && std::abs(ly - 150.0) < 0.001,
		"resolveOutputPoint translates output origin");

	expect(remote_input::resolveOutputPoint(
			   -50.0, 9999.0, 100, 200, 800, 600, lx, ly),
		"resolveOutputPoint clamps out-of-range coordinates");
	expect(std::abs(lx - 100.0) < 0.001 && std::abs(ly - 800.0) < 0.001,
		"resolveOutputPoint clamped values match edges");

	expect(!remote_input::resolveOutputPoint(0.0, 0.0, 0, 0, 0, 1080, lx, ly),
		"resolveOutputPoint rejects empty output");
	return 0;
}
