// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/XwaylandTitleBar.hpp"

#include "pane/CairoBuffer.hpp"
#include "pane/Wlroots.hpp"

extern "C" {
#include <cairo.h>
#include <pango/pangocairo.h>
}

#include <algorithm>
#include <cmath>

namespace pane {
namespace {

constexpr double fontPixels = 14.0;
constexpr double textPadding = 12.0;
constexpr double iconSize = 12.0;

void setColour(cairo_t* cr, const RgbaColor& colour) {
	cairo_set_source_rgba(cr, colour.r, colour.g, colour.b, colour.a);
}

// Icons are drawn in layout units (the context is already scaled), centred
// in a button cell whose left edge is `left`.
void drawMinimize(cairo_t* cr, double left) {
	const double cx = left + XwaylandTitleBar::buttonWidth / 2.0;
	const double cy = XwaylandTitleBar::height / 2.0;
	cairo_move_to(cr, cx - iconSize / 2.0, cy + iconSize / 4.0);
	cairo_line_to(cr, cx + iconSize / 2.0, cy + iconSize / 4.0);
	cairo_stroke(cr);
}

void drawMaximize(cairo_t* cr, double left, bool maximized) {
	const double cx = left + XwaylandTitleBar::buttonWidth / 2.0;
	const double cy = XwaylandTitleBar::height / 2.0;
	const double half = iconSize / 2.0;
	if (!maximized) {
		cairo_rectangle(cr, cx - half, cy - half, iconSize, iconSize);
		cairo_stroke(cr);
		return;
	}
	// Restore: two overlapping squares.
	const double size = iconSize * 0.75;
	const double offset = iconSize - size;
	cairo_rectangle(cr, cx - half, cy - half + offset, size, size);
	cairo_stroke(cr);
	cairo_move_to(cr, cx - half + offset, cy - half + offset);
	cairo_line_to(cr, cx - half + offset, cy - half);
	cairo_line_to(cr, cx + half, cy - half);
	cairo_line_to(cr, cx + half, cy + half - offset);
	cairo_line_to(cr, cx - half + size, cy + half - offset);
	cairo_stroke(cr);
}

void drawClose(cairo_t* cr, double left) {
	const double cx = left + XwaylandTitleBar::buttonWidth / 2.0;
	const double cy = XwaylandTitleBar::height / 2.0;
	const double half = iconSize / 2.0;
	cairo_move_to(cr, cx - half, cy - half);
	cairo_line_to(cr, cx + half, cy + half);
	cairo_move_to(cr, cx + half, cy - half);
	cairo_line_to(cr, cx - half, cy + half);
	cairo_stroke(cr);
}

} // namespace

void drawXwaylandTitleBar(cairo_t* cr, int width, int height,
		int buttonWidth, double scale, const std::string& title, bool active,
		bool maximized, MainColor mainColor, ColorScheme colorScheme) {
	const TitleBarColors colors = titleBarColors(mainColor, colorScheme);
	const RgbaColor background =
		active ? colors.activeBackground : colors.inactiveBackground;
	const RgbaColor foreground =
		active ? colors.activeForeground : colors.inactiveForeground;
	const double dWidth = width;
	const double dHeight = height;
	const double dButtonWidth = buttonWidth;
	cairo_scale(cr, scale, scale);
	setColour(cr, background);
	cairo_rectangle(cr, 0, 0, dWidth, dHeight);
	cairo_fill(cr);

	setColour(cr, colors.border);
	cairo_rectangle(cr, 0, dHeight - 1.0, dWidth, 1.0);
	cairo_fill(cr);

	setColour(cr, foreground);
	cairo_set_line_width(cr, 1.5);
	const double buttonsLeft = dWidth - 3.0 * dButtonWidth;
	drawMinimize(cr, buttonsLeft);
	drawMaximize(cr, buttonsLeft + dButtonWidth, maximized);
	drawClose(cr, buttonsLeft + 2.0 * dButtonWidth);

	const double textWidth = buttonsLeft - 2.0 * textPadding;
	if (textWidth <= 0.0 || title.empty()) return;
	PangoLayout* layout = pango_cairo_create_layout(cr);
	PangoFontDescription* font = pango_font_description_from_string("Sans");
	pango_font_description_set_absolute_size(font, fontPixels * PANGO_SCALE);
	pango_layout_set_font_description(layout, font);
	pango_font_description_free(font);
	pango_layout_set_text(layout, title.c_str(), -1);
	pango_layout_set_single_paragraph_mode(layout, TRUE);
	pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
	pango_layout_set_width(layout, static_cast<int>(textWidth * PANGO_SCALE));
	int textPixelsWidth = 0;
	int textPixelsHeight = 0;
	pango_layout_get_pixel_size(layout, &textPixelsWidth, &textPixelsHeight);
	cairo_move_to(cr, textPadding, (dHeight - textPixelsHeight) / 2.0);
	pango_cairo_show_layout(cr, layout);
	g_object_unref(layout);
}

XwaylandTitleBar::XwaylandTitleBar(wlr_scene_tree* parent)
	: tree_{wlr_scene_tree_create(parent)} {}

XwaylandTitleBar::~XwaylandTitleBar() {
	if (tree_) wlr_scene_node_destroy(&tree_->node);
}

void XwaylandTitleBar::update(int width, const std::string& title,
		bool active, bool maximized, double scale,
		MainColor mainColor, ColorScheme colorScheme) {
	if (drawn_ && width == width_ && title == title_ && active == active_ &&
			maximized == maximized_ && scale == scale_ &&
			mainColor == mainColor_ && colorScheme == colorScheme_) {
		return;
	}
	width_ = width;
	title_ = title;
	active_ = active;
	maximized_ = maximized;
	scale_ = scale > 0.0 ? scale : 1.0;
	mainColor_ = mainColor;
	colorScheme_ = colorScheme;
	render();
}

void XwaylandTitleBar::setEnabled(bool enabled) {
	enabled_ = enabled;
	if (tree_) wlr_scene_node_set_enabled(&tree_->node, enabled);
}

XwaylandTitleBar::Part XwaylandTitleBar::partAt(double x, double y) const noexcept {
	return enabled_ ? partAt(width_, x, y) : Part::None;
}

bool XwaylandTitleBar::contains(const wlr_scene_node* node) const noexcept {
	return node && buffer_ && node == &buffer_->node;
}

void XwaylandTitleBar::render() {
	if (!tree_ || width_ <= 0) return;
	const int pixelWidth = std::max(1,
		static_cast<int>(std::lround(width_ * scale_)));
	const int pixelHeight = std::max(1,
		static_cast<int>(std::lround(height * scale_)));
	wlr_buffer* buffer = createCairoBuffer(pixelWidth, pixelHeight,
		[&](cairo_t* cr) {
			drawXwaylandTitleBar(cr, width_, height, buttonWidth, scale_,
				title_, active_, maximized_, mainColor_, colorScheme_);
		});
	if (!buffer) return;
	if (!buffer_) {
		buffer_ = wlr_scene_buffer_create(tree_, buffer);
	} else {
		wlr_scene_buffer_set_buffer(buffer_, buffer);
	}
	wlr_buffer_drop(buffer);
	if (!buffer_) return;
	wlr_scene_buffer_set_dest_size(buffer_, width_, height);
	drawn_ = true;
}

} // namespace pane
