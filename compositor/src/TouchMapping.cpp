// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchMapping.hpp"

#include <algorithm>

namespace pane {

TouchMap resolveTouchAuto(const std::vector<std::string>& touches,
	const std::vector<std::string>& outputs) {
	if (touches.size() == 1 && outputs.size() == 1) {
		return {{outputs.front(), touches}};
	}
	return {};
}

TouchMap resolveTouchEffective(const TouchMap& manual,
	const std::vector<std::string>& touches,
	const std::vector<std::string>& outputs) {
	TouchMap effective = resolveTouchAuto(touches, outputs);
	for (const auto& [output, names] : manual) {
		if (std::find(outputs.begin(), outputs.end(), output) ==
			outputs.end()) {
			continue;
		}
		std::vector<std::string> kept;
		for (const auto& name : names) {
			if (std::find(touches.begin(), touches.end(), name) !=
				touches.end()) {
				kept.push_back(name);
			}
		}
		effective[output] = kept;
	}
	return effective;
}

std::optional<std::string> touchMapOutputFor(
	const TouchMap& map, const std::string& device) {
	for (const auto& [output, names] : map) {
		if (std::find(names.begin(), names.end(), device) != names.end()) {
			return output;
		}
	}
	return std::nullopt;
}

} // namespace pane
