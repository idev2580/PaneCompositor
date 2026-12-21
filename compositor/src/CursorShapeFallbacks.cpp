// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/CursorShapeFallbacks.hpp"

#include <map>

namespace pane {
namespace {

const std::map<std::string, std::vector<std::string>, std::less<>>&
fallbackTable() {
	static const std::map<std::string, std::vector<std::string>, std::less<>>
		table{
			{"n-resize", {"ns-resize", "row-resize", "top_side", "sb_v_double_arrow"}},
			{"s-resize", {"ns-resize", "row-resize", "bottom_side", "sb_v_double_arrow"}},
			{"e-resize", {"ew-resize", "col-resize", "right_side", "sb_h_double_arrow"}},
			{"w-resize", {"ew-resize", "col-resize", "left_side", "sb_h_double_arrow"}},
			{"ne-resize", {"nesw-resize", "top_right_corner", "bd_double_arrow"}},
			{"sw-resize", {"nesw-resize", "bottom_left_corner", "bd_double_arrow"}},
			{"nw-resize", {"nwse-resize", "top_left_corner", "fd_double_arrow"}},
			{"se-resize", {"nwse-resize", "bottom_right_corner", "fd_double_arrow"}},
			{"ns-resize", {"row-resize", "sb_v_double_arrow", "n-resize"}},
			{"ew-resize", {"col-resize", "sb_h_double_arrow", "e-resize"}},
			{"nesw-resize", {"ne-resize", "bd_double_arrow"}},
			{"nwse-resize", {"nw-resize", "fd_double_arrow"}},
			{"col-resize", {"ew-resize", "sb_h_double_arrow", "e-resize"}},
			{"row-resize", {"ns-resize", "sb_v_double_arrow", "n-resize"}},
		};
	return table;
}

} // namespace

std::vector<std::string> cursorShapeCandidates(const char* shapeName) {
	std::vector<std::string> candidates;
	if (shapeName) {
		candidates.emplace_back(shapeName);
		const auto found = fallbackTable().find(shapeName);
		if (found != fallbackTable().end()) {
			candidates.insert(
				candidates.end(), found->second.begin(), found->second.end());
		}
	}
	return candidates;
}

} // namespace pane
