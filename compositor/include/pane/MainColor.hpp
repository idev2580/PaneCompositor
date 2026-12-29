// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <array>
#include <optional>
#include <string_view>

namespace pane {

// Main colour of the colour scheme (requirement 23): purple by default,
// blue as the alternative. The settings daemon pushes the stored choice
// through org.pane.Compositor.Shell SetMainColor.
enum class MainColor { Purple, Blue };

// Dark (default) or light scheme, pushed through SetColorScheme.
enum class ColorScheme { Dark, Light };

// "purple" or "blue"; anything else is not a main colour.
[[nodiscard]] std::optional<MainColor> mainColorFromName(std::string_view name) noexcept;

// "dark" or "light"; anything else is not a colour scheme.
[[nodiscard]] std::optional<ColorScheme> colorSchemeFromName(std::string_view name) noexcept;

// Colours of the maximize preview in the main colour. wlroots scene
// colours are premultiplied by alpha: every channel is at most alpha.
struct PreviewColors {
	std::array<float, 4> fill;
	std::array<float, 4> border;
};
[[nodiscard]] PreviewColors previewColors(MainColor color, ColorScheme scheme) noexcept;

// Colours of the compositor-drawn Xwayland title bar, matching
// shell/ui/Theme.qml (surface, background, border, text, textDisabled).
struct RgbaColor {
	double r;
	double g;
	double b;
	double a;
};
struct TitleBarColors {
	RgbaColor activeBackground;
	RgbaColor inactiveBackground;
	RgbaColor border;
	RgbaColor activeForeground;
	RgbaColor inactiveForeground;
};
[[nodiscard]] TitleBarColors titleBarColors(MainColor color, ColorScheme scheme) noexcept;

} // namespace pane
