// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/MainColor.hpp"

#include <string>

typedef struct _cairo cairo_t;
struct wlr_scene_buffer;
struct wlr_scene_node;
struct wlr_scene_tree;

namespace pane {

// Actual Cairo/Pango drawing routine for an Xwayland title bar, shared by
// XwaylandTitleBar::render() and rendering regression tests.
void drawXwaylandTitleBar(cairo_t* cr, int width, int height,
	int buttonWidth, double scale, const std::string& title, bool active,
	bool maximized, MainColor mainColor, ColorScheme colorScheme);

// The title bar the compositor draws above an X11 window that does not draw
// its own (user decision X6 in docs/design/Xwayland.md): a drag area with the
// window title, then minimize, maximize and close icon buttons on the right.
// Drawn with cairo and pango into one scene buffer.
class XwaylandTitleBar final {
public:
	// Layout pixels. Large enough to be dragged and tapped by a finger.
	static constexpr int height = 40;
	static constexpr int buttonWidth = 48;
	// The bar is never narrower than its three buttons plus a drag area
	// of the same width, even over a narrower window (it then sticks out
	// on the right), so every window can still be moved and closed.
	static constexpr int minimumWidth = 4 * buttonWidth;

	enum class Part {
		None,
		Drag,
		Minimize,
		Maximize,
		Close,
	};

	explicit XwaylandTitleBar(wlr_scene_tree* parent);
	~XwaylandTitleBar();

	XwaylandTitleBar(const XwaylandTitleBar&) = delete;
	XwaylandTitleBar& operator=(const XwaylandTitleBar&) = delete;

	// Redraws when anything shown changed. `scale` is the output scale the
	// bar is drawn for (buffer pixels per layout pixel).
	void update(int width, const std::string& title, bool active,
		bool maximized, double scale,
		MainColor mainColor = MainColor::Purple,
		ColorScheme colorScheme = ColorScheme::Dark);
	void setEnabled(bool enabled);
	[[nodiscard]] bool enabled() const noexcept { return enabled_; }
	// The part under a point given relative to the bar's top-left corner.
	[[nodiscard]] Part partAt(double x, double y) const noexcept;
	[[nodiscard]] static constexpr Part partAt(int width, double x, double y) noexcept {
		if (x < 0.0 || y < 0.0 || x >= width || y >= height) return Part::None;
		const double fromRight = width - x;
		if (fromRight <= buttonWidth) return Part::Close;
		if (fromRight <= 2.0 * buttonWidth) return Part::Maximize;
		if (fromRight <= 3.0 * buttonWidth) return Part::Minimize;
		return Part::Drag;
	}
	// True when `node` (from wlr_scene_node_at) is this bar.
	[[nodiscard]] bool contains(const wlr_scene_node* node) const noexcept;

private:
	void render();

	wlr_scene_tree* tree_{};
	wlr_scene_buffer* buffer_{};
	int width_{};
	std::string title_;
	bool active_{};
	bool maximized_{};
	double scale_{1.0};
	MainColor mainColor_{MainColor::Purple};
	ColorScheme colorScheme_{ColorScheme::Dark};
	bool enabled_{true};
	bool drawn_{};
};

} // namespace pane
