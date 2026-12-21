// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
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
	// The edge is the main colour's middle shade, opaque: #8b5cf6 / #3b82f6.
	// The preview lies over application windows, which may be light or dark
	// whatever the shell's scheme is, and this shade is at least 3:1 against
	// both white and near-black windows. The inside is a faint 18 % tint:
	// #4c339f / #2c54bf in the dark scheme, the main colour (#7c3aed /
	// #2563eb) in the light one.
	const bool light = scheme == ColorScheme::Light;
	switch (color) {
	case MainColor::Blue:
		return {light ? std::array{0.026F, 0.070F, 0.166F, 0.18F} : std::array{0.031F, 0.059F, 0.135F, 0.18F},
			{0.231F, 0.510F, 0.965F, 1.0F}};
	case MainColor::Purple:
		break;
	}
	return {light ? std::array{0.088F, 0.041F, 0.167F, 0.18F} : std::array{0.054F, 0.036F, 0.112F, 0.18F},
		{0.545F, 0.361F, 0.965F, 1.0F}};
}

} // namespace pane
