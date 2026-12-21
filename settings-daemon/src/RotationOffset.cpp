// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/RotationOffset.hpp"

namespace pane::daemon {

bool RotationOffset::isValid(int degrees) {
	return degrees == 0 || degrees == 90 || degrees == 180 || degrees == 270;
}

unsigned RotationOffset::apply(unsigned sensor, int offsetDegrees) {
	const unsigned steps =
		static_cast<unsigned>(offsetDegrees / 90) % 4U;
	return (sensor % 4U + steps) % 4U;
}

} // namespace pane::daemon
