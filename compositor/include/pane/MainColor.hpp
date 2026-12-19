#pragma once

#include <array>
#include <optional>
#include <string_view>

namespace pane {

// Main colour of the colour scheme (requirement 23): purple by default,
// blue as the alternative. The settings daemon pushes the stored choice
// through org.pane.Compositor.Shell SetMainColor.
enum class MainColor { Purple, Blue };

// "purple" or "blue"; anything else is not a main colour.
[[nodiscard]] std::optional<MainColor> mainColorFromName(std::string_view name) noexcept;

// Colours of the maximize preview in the main colour. wlroots scene
// colours are premultiplied by alpha: every channel is at most alpha.
struct PreviewColors {
	std::array<float, 4> fill;
	std::array<float, 4> border;
};
[[nodiscard]] PreviewColors previewColors(MainColor color) noexcept;

} // namespace pane
