// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <string>
#include <vector>

namespace pane {

// Ordered XCursor names to try for one cursor-shape request, most
// specific first. Thin themes may lack the modern directional names
// ("nw-resize") while carrying the axis ("nwse-resize") or legacy X11
// core ("top_left_corner", "fd_double_arrow") equivalents; every alias
// below is either a freedesktop cursor-spec name or X11 core content
// verified present in shipped Adwaita/Breeze themes. Unknown primaries
// pass through alone. Pure, so it unit-tests without wlroots.
[[nodiscard]] std::vector<std::string> cursorShapeCandidates(
	const char* shapeName);

} // namespace pane
