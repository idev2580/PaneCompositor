// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/MainColor.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}

// wlroots scene colours are premultiplied: no channel may exceed alpha.
bool premultiplied(const std::array<float, 4>& color) {
	return color[0] <= color[3] && color[1] <= color[3] && color[2] <= color[3] &&
		color[3] > 0.0F && color[3] <= 1.0F;
}

double linearChannel(double c) {
	return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double luminance(const pane::RgbaColor& c) {
	return 0.2126 * linearChannel(c.r) + 0.7152 * linearChannel(c.g) +
		0.0722 * linearChannel(c.b);
}

double contrastRatio(const pane::RgbaColor& a, const pane::RgbaColor& b) {
	const double l1 = luminance(a);
	const double l2 = luminance(b);
	return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
}
}

int main() {
	require(pane::mainColorFromName("purple") == pane::MainColor::Purple,
		"purple must name the purple main colour");
	require(pane::mainColorFromName("blue") == pane::MainColor::Blue,
		"blue must name the blue main colour");
	require(!pane::mainColorFromName("Purple"), "names are lower case only");
	require(!pane::mainColorFromName(""), "an empty name is not a main colour");
	require(!pane::mainColorFromName("green"), "green is not a main colour");

	require(pane::colorSchemeFromName("dark") == pane::ColorScheme::Dark,
		"dark must name the dark scheme");
	require(pane::colorSchemeFromName("light") == pane::ColorScheme::Light,
		"light must name the light scheme");
	require(!pane::colorSchemeFromName("Dark"), "scheme names are lower case only");
	require(!pane::colorSchemeFromName("purple"), "purple is not a colour scheme");

	for (const auto scheme : {pane::ColorScheme::Dark, pane::ColorScheme::Light}) {
		for (const auto color : {pane::MainColor::Purple, pane::MainColor::Blue}) {
			const auto colors = pane::previewColors(color, scheme);
			require(premultiplied(colors.fill), "preview fill must be premultiplied");
			require(premultiplied(colors.border), "preview border must be premultiplied");
		}
		const auto purple = pane::previewColors(pane::MainColor::Purple, scheme);
		const auto blue = pane::previewColors(pane::MainColor::Blue, scheme);
		require(purple.border != blue.border, "purple and blue previews must differ");
		// Purple leans red over green; blue leans green over red.
		require(purple.border[0] > purple.border[1], "purple border must lean red");
		require(blue.border[1] > blue.border[0], "blue border must lean green");
	}
	// The edge lies over windows of either brightness, so it is the same
	// opaque shade in both schemes; the scheme changes only the inside tint.
	for (const auto color : {pane::MainColor::Purple, pane::MainColor::Blue}) {
		const auto dark = pane::previewColors(color, pane::ColorScheme::Dark);
		const auto light = pane::previewColors(color, pane::ColorScheme::Light);
		require(light.border == dark.border, "the preview edge must not depend on the scheme");
		require(dark.border[3] == 1.0F, "the preview edge must be opaque");
		require(light.fill != dark.fill, "the inside tint must follow the scheme");
	}

	// Xwayland title bar colours follow all four Theme.qml combinations and
	// preserve at least 4.5:1 contrast for active text and icons.
	for (const auto scheme : {pane::ColorScheme::Dark, pane::ColorScheme::Light}) {
		const auto purple = pane::titleBarColors(pane::MainColor::Purple, scheme);
		const auto blue = pane::titleBarColors(pane::MainColor::Blue, scheme);
		require(purple.activeBackground.r != blue.activeBackground.r ||
				purple.activeBackground.g != blue.activeBackground.g ||
				purple.activeBackground.b != blue.activeBackground.b,
			"title bar surface must differ between purple and blue");
		require(contrastRatio(purple.activeForeground, purple.activeBackground) >= 4.5,
			"purple title bar active foreground must meet 4.5:1 contrast");
		require(contrastRatio(blue.activeForeground, blue.activeBackground) >= 4.5,
			"blue title bar active foreground must meet 4.5:1 contrast");
		require(contrastRatio(purple.inactiveForeground, purple.inactiveBackground) >= 3.0,
			"purple title bar inactive foreground must remain legible");
		require(contrastRatio(blue.inactiveForeground, blue.inactiveBackground) >= 3.0,
			"blue title bar inactive foreground must remain legible");
	}
	const auto darkPurple = pane::titleBarColors(pane::MainColor::Purple, pane::ColorScheme::Dark);
	const auto lightPurple = pane::titleBarColors(pane::MainColor::Purple, pane::ColorScheme::Light);
	require(luminance(darkPurple.activeBackground) < luminance(lightPurple.activeBackground),
		"light title bar must be brighter than dark title bar");
	return EXIT_SUCCESS;
}
