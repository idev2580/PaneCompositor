// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/DisplayModes.hpp"
#include "pane/Wlroots.hpp"
#include "pane/SessionOutput.hpp"
#include "pane/SignalListener.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>

namespace {

const pane::DisplayMode* findByWidth(const pane::DisplayModeList& modes,
	std::int32_t width) {
	for (const auto& mode : modes) {
		if (mode.width == width) {
			return &mode;
		}
	}
	return nullptr;
}

void checkCollectModes() {
	wl_list list;
	wl_list_init(&list);
	wlr_output_mode first{};
	first.width = 1920;
	first.height = 1080;
	first.refresh = 60000;
	first.preferred = true;
	wlr_output_mode second{};
	second.width = 1280;
	second.height = 720;
	second.refresh = 60000;
	second.preferred = false;
	wl_list_insert(&list, &first.link);
	wl_list_insert(list.prev, &second.link);

	const pane::DisplayModeList modes =
		pane::collectModes(&list, &second);
	assert(modes.size() == 2);
	const pane::DisplayMode* high = findByWidth(modes, 1920);
	const pane::DisplayMode* low = findByWidth(modes, 1280);
	assert(high && high->height == 1080 && high->refresh == 60000);
	assert(high->preferred && !high->current);
	assert(low && low->height == 720 && low->refresh == 60000);
	assert(!low->preferred && low->current);

	wl_list empty;
	wl_list_init(&empty);
	assert(pane::collectModes(&empty, nullptr).empty());
	assert(pane::collectModes(nullptr, nullptr).empty());
}

void checkCurrentModeReport() {
	// Backends without a mode list still report their current state.
	const pane::DisplayModeList synthesized =
		pane::withCurrentModeReport({}, 1280, 720, 0);
	assert(synthesized.size() == 1);
	assert(synthesized[0].width == 1280);
	assert(synthesized[0].height == 720);
	assert(synthesized[0].refresh == 0);
	assert(synthesized[0].preferred);
	assert(synthesized[0].current);

	// A reported list passes through untouched.
	const pane::DisplayModeList reported{
		pane::DisplayMode{.width = 1920, .height = 1080, .refresh = 60000,
			.preferred = true, .current = true},
	};
	const pane::DisplayModeList kept =
		pane::withCurrentModeReport(reported, 1920, 1080, 60000);
	assert(kept.size() == 1 && kept[0].width == 1920);

	// Nothing is invented when there is no current size either.
	assert(pane::withCurrentModeReport({}, 0, 0, 0).empty());
	assert(pane::withCurrentModeReport({}, 0, 720, 0).empty());
	assert(pane::withCurrentModeReport({}, 1280, 0, 0).empty());
}

void checkSessionOutput() {
	pane::SessionOutput saved{
		.info = {.name = "DP-1", .make = "Pane", .model = "Panel",
			.serial = "123", .width = 2560, .height = 1600, .refresh = 59950,
			.scale = 1.75, .transform = 1, .x = -915, .y = 150, .enabled = true}
	};
	assert(saved.matches("DP-1", "Pane", "Panel", "123"));
	assert(!saved.matches("DP-1", "Pane", "Panel", "456"));
	assert(!saved.matches("DP-2", "Pane", "Panel", "123"));
	const auto config = saved.config();
	assert(config.hasMode && config.width == 2560 && config.height == 1600);
	assert(config.refresh == 59950 && config.hasScale && config.scale == 1.75);
	assert(config.hasPosition && config.x == -915 && config.y == 150);
	assert(config.hasTransform && config.transform == 1);
	saved.automatic = true;
	saved.info.enabled = false;
	const auto disabled = saved.config();
	assert(disabled.hasEnabled && !disabled.enabled && !disabled.hasMode);
	assert(!disabled.hasPosition);
}

void checkSessionListenerOrder() {
	wl_signal signal;
	wl_signal_init(&signal);
	std::string order;
	pane::SignalListener drm{&order, [](wl_listener* listener, void*) {
		pane::SignalListener::owner<std::string>(listener) += "drm ";
	}};
	pane::SignalListener save{&order, [](wl_listener* listener, void*) {
		pane::SignalListener::owner<std::string>(listener) += "save ";
	}};
	pane::SignalListener finish{&order, [](wl_listener* listener, void*) {
		pane::SignalListener::owner<std::string>(listener) += "finish ";
	}};
	drm.connect(signal);
	save.connectFirst(signal);
	finish.connect(signal);
	wl_signal_emit_mutable(&signal, nullptr);
	assert(order == "save drm finish ");
}

} // namespace

int main() {
	checkSessionOutput();
	checkSessionListenerOrder();
	checkCollectModes();
	checkCurrentModeReport();
	std::puts("pane-display-modes: all checks passed");
	return 0;
}
