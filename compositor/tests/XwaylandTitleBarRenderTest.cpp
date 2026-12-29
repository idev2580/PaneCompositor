// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/MainColor.hpp"
#include "pane/XwaylandTitleBar.hpp"

extern "C" {
#include <cairo.h>
}

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}

struct Pixel {
	std::uint8_t r;
	std::uint8_t g;
	std::uint8_t b;
};

Pixel pixelAt(cairo_surface_t* surface, int x, int y) {
	const int stride = cairo_image_surface_get_stride(surface);
	const auto* data = cairo_image_surface_get_data(surface);
	const auto* p = data + y * stride + x * 4;
	return {p[2], p[1], p[0]};
}

bool nearColor(const Pixel& p, const pane::RgbaColor& c) {
	return std::abs(int(p.r) - int(std::lround(c.r * 255.0))) <= 1 &&
		std::abs(int(p.g) - int(std::lround(c.g * 255.0))) <= 1 &&
		std::abs(int(p.b) - int(std::lround(c.b * 255.0))) <= 1;
}

void renderAndCheck(pane::MainColor mainColor, pane::ColorScheme scheme,
		bool active, const std::string& outPath) {
	constexpr int width = 480;
	constexpr int height = pane::XwaylandTitleBar::height;
	cairo_surface_t* surface =
		cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
	require(cairo_surface_status(surface) == CAIRO_STATUS_SUCCESS,
		"cairo surface creation failed");
	cairo_t* cr = cairo_create(surface);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
	pane::drawXwaylandTitleBar(cr, width, height,
		pane::XwaylandTitleBar::buttonWidth, 1.0,
		active ? "Xwayland Demo — Active" : "Xwayland Demo — Inactive",
		active, false, mainColor, scheme);
	cairo_destroy(cr);
	cairo_surface_flush(surface);

	const auto colors = pane::titleBarColors(mainColor, scheme);
	const auto expectedBg =
		active ? colors.activeBackground : colors.inactiveBackground;
	// Top-left margin pixel is always pure title bar background.
	const Pixel bg = pixelAt(surface, 4, 4);
	require(nearColor(bg, expectedBg),
		"rendered title bar background must match Theme.qml color");

	if (!outPath.empty()) {
		require(cairo_surface_write_to_png(surface, outPath.c_str()) ==
			CAIRO_STATUS_SUCCESS, "failed to write title bar PNG");
	}
	cairo_surface_destroy(surface);
}
} // namespace

int main() {
	const char* shotDirEnv = std::getenv("TITLEBAR_TEST_SHOTS");
	const std::string shotDir = shotDirEnv ? shotDirEnv : "";
	if (!shotDir.empty()) {
		std::filesystem::create_directories(shotDir);
	}
	auto pathFor = [&](const char* name) -> std::string {
		return shotDir.empty() ? std::string{} : shotDir + "/" + name;
	};
	renderAndCheck(pane::MainColor::Purple, pane::ColorScheme::Dark, true,
		pathFor("titlebar-dark-purple-active.png"));
	renderAndCheck(pane::MainColor::Purple, pane::ColorScheme::Dark, false,
		pathFor("titlebar-dark-purple-inactive.png"));
	renderAndCheck(pane::MainColor::Blue, pane::ColorScheme::Light, true,
		pathFor("titlebar-light-blue-active.png"));
	renderAndCheck(pane::MainColor::Blue, pane::ColorScheme::Light, false,
		pathFor("titlebar-light-blue-inactive.png"));
	renderAndCheck(pane::MainColor::Blue, pane::ColorScheme::Dark, true,
		pathFor("titlebar-dark-blue-active.png"));
	renderAndCheck(pane::MainColor::Purple, pane::ColorScheme::Light, true,
		pathFor("titlebar-light-purple-active.png"));
	return EXIT_SUCCESS;
}
