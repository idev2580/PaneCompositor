// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/MainColor.hpp"
#include <cstdint>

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

namespace {
constexpr RgbaColor hex(std::uint32_t rgb, std::uint8_t alpha = 0xff) noexcept {
	return {((rgb >> 16) & 0xff) / 255.0,
		((rgb >> 8) & 0xff) / 255.0,
		(rgb & 0xff) / 255.0,
		alpha / 255.0};
}
} // namespace

TitleBarColors titleBarColors(MainColor color, ColorScheme scheme) noexcept {
	const bool light = scheme == ColorScheme::Light;
	const bool blue = color == MainColor::Blue;
	if (light && blue) {
		return {
			hex(0xdfe9ff), // surface
			hex(0xf1f6ff), // background
			hex(0x132a57, 0x24), // border
			hex(0x0e1a33), // text
			hex(0x6f7f9f), // textDisabled
		};
	}
	if (light) {
		return {
			hex(0xe8e0ff), // surface
			hex(0xf6f2ff), // background
			hex(0x291f5a, 0x24), // border
			hex(0x1c1433), // text
			hex(0x7a6f9e), // textDisabled
		};
	}
	if (blue) {
		return {
			hex(0x1a2a52), // surface
			hex(0x0e1630), // background
			hex(0xffffff, 0x2a), // border
			hex(0xf2f7ff), // text
			hex(0x7b8bad), // textDisabled
		};
	}
	return {
		hex(0x2a2150), // surface
		hex(0x17122b), // background
		hex(0xffffff, 0x2a), // border
		hex(0xf6f3ff), // text
		hex(0x8b81ad), // textDisabled
	};
}

} // namespace pane
