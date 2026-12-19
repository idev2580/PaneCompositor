#include "pane/MainColor.hpp"

namespace pane {

std::optional<MainColor> mainColorFromName(std::string_view name) noexcept {
	if (name == "purple") return MainColor::Purple;
	if (name == "blue") return MainColor::Blue;
	return std::nullopt;
}

PreviewColors previewColors(MainColor color) noexcept {
	// A faint tint of the main colour inside, its light shade (the shell's
	// accentText, #c4b5fd / #93c5fd) on the edge.
	switch (color) {
	case MainColor::Blue:
		return {{0.031F, 0.059F, 0.135F, 0.18F}, {0.519F, 0.696F, 0.893F, 0.9F}};
	case MainColor::Purple:
		break;
	}
	return {{0.054F, 0.036F, 0.112F, 0.18F}, {0.692F, 0.639F, 0.893F, 0.9F}};
}

} // namespace pane
