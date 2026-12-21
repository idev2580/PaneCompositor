// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

namespace pane::daemon {

// Computes physical display DPI and recommended HiDPI scale factor from
// EDID physical dimensions (in millimetres) and mode resolution (in pixels).
class HiDpiScale final {
public:
	// Horizontal DPI from pixel width and physical width in mm; 0 when unknown.
	[[nodiscard]] static double dpi(
		int widthPx, int heightPx, int physWidthMm, int physHeightMm);

	// Recommended scale snapped to 0.25 increments in [1.0, 4.0].
	// Returns 1.0 when physical size is unknown or DPI is below the HiDPI
	// threshold (135 DPI).
	[[nodiscard]] static double recommendedScale(
		int widthPx, int heightPx, int physWidthMm, int physHeightMm);
};

} // namespace pane::daemon
