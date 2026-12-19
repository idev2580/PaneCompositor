#include "pane/MainColor.hpp"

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
}

int main() {
	require(pane::mainColorFromName("purple") == pane::MainColor::Purple,
		"purple must name the purple main colour");
	require(pane::mainColorFromName("blue") == pane::MainColor::Blue,
		"blue must name the blue main colour");
	require(!pane::mainColorFromName("Purple"), "names are lower case only");
	require(!pane::mainColorFromName(""), "an empty name is not a main colour");
	require(!pane::mainColorFromName("green"), "green is not a main colour");

	for (const auto color : {pane::MainColor::Purple, pane::MainColor::Blue}) {
		const auto colors = pane::previewColors(color);
		require(premultiplied(colors.fill), "preview fill must be premultiplied");
		require(premultiplied(colors.border), "preview border must be premultiplied");
	}
	const auto purple = pane::previewColors(pane::MainColor::Purple);
	const auto blue = pane::previewColors(pane::MainColor::Blue);
	require(purple.border != blue.border, "purple and blue previews must differ");
	// Purple leans red over green; blue leans green over red.
	require(purple.border[0] > purple.border[1], "purple border must lean red");
	require(blue.border[1] > blue.border[0], "blue border must lean green");
	return EXIT_SUCCESS;
}
