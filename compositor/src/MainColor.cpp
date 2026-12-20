#include "pane/MainColor.hpp"

namespace pane {

std::optional<MainColor> mainColorFromName(std::string_view name) noexcept {
	if (name == "purple") return MainColor::Purple;
	if (name == "blue") return MainColor::Blue;
	return std::nullopt;
}

std::optional<ColorScheme> colorSchemeFromName(std::string_view name) noexcept {
	if (name == "dark") return ColorScheme::Dark;
	if (name == "light") return ColorScheme::Light;
	return std::nullopt;
}

PreviewColors previewColors(MainColor color, ColorScheme scheme) noexcept {
	// The edge is the shell's accentText of the scheme at 90 %: the light
	// shade (#c4b5fd / #93c5fd) for the dark scheme, the deep shade
	// (#6d28d9 / #1d4ed8) for the light one, so it shows over the windows
	// of that scheme. The inside is a faint 18 % tint: #4c339f / #2c54bf
	// in the dark scheme, the main colour (#7c3aed / #2563eb) in the light.
	const bool light = scheme == ColorScheme::Light;
	switch (color) {
	case MainColor::Blue:
		if (light) return {{0.026F, 0.070F, 0.166F, 0.18F}, {0.102F, 0.275F, 0.762F, 0.9F}};
		return {{0.031F, 0.059F, 0.135F, 0.18F}, {0.519F, 0.696F, 0.893F, 0.9F}};
	case MainColor::Purple:
		break;
	}
	if (light) return {{0.087F, 0.041F, 0.167F, 0.18F}, {0.385F, 0.141F, 0.766F, 0.9F}};
	return {{0.054F, 0.036F, 0.112F, 0.18F}, {0.692F, 0.639F, 0.893F, 0.9F}};
}

} // namespace pane
