// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

namespace pane::daemon {

// Per-monitor auto-rotate correction for sensor-vs-panel mounting skew.
// The stored value is one of 0/90/180/270 (degrees); the final transform
// is (sensor + offset/90) % 4. Both inputs stay in the 0-3 rotation range:
// flipped transforms (4-7) only exist as manual settings and never meet
// the offset. See dev-prompt-29's review for the rationale.
class RotationOffset {
public:
	[[nodiscard]] static bool isValid(int degrees);
	[[nodiscard]] static unsigned apply(unsigned sensor, int offsetDegrees);
};

} // namespace pane::daemon
