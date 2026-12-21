// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <cstdint>
#include <memory>
#include <optional>

struct wlr_layer_surface_v1;
struct wlr_scene_layer_surface_v1;
struct wlr_surface;

namespace pane {

class Server;
class LauncherCapture;

class LayerSurface final {
public:
	static std::unique_ptr<LayerSurface> create(Server& server,
		wlr_layer_surface_v1* layerSurface);
	~LayerSurface();

	LayerSurface(const LayerSurface&) = delete;
	LayerSurface& operator=(const LayerSurface&) = delete;

	[[nodiscard]] wlr_layer_surface_v1* surface() const noexcept {
		return layerSurface_;
	}
	[[nodiscard]] bool owns(wlr_surface* surface) const noexcept;
	// True between the map and unmap events. Kept here so that it is
	// already false while the unmap handler moves keyboard focus away.
	[[nodiscard]] bool mapped() const noexcept { return mapped_; }
	LauncherCapture* launcher() const { return launcher_.get(); }
	void configure();

private:
	LayerSurface(Server& server, wlr_layer_surface_v1* layerSurface) noexcept;
	bool initialize();

	static void handleCommit(wl_listener* listener, void* data);
	static void handleMap(wl_listener* listener, void* data);
	static void handleUnmap(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);
	static void handleOutputDestroy(wl_listener* listener, void* data);

	struct ConfigureSnapshot {
		std::uint32_t desiredWidth{};
		std::uint32_t desiredHeight{};
		std::uint32_t anchor{};
		std::uint32_t actualWidth{};
		std::uint32_t actualHeight{};
		int areaX{};
		int areaY{};
		int areaWidth{};
		int areaHeight{};
		bool operator==(const ConfigureSnapshot&) const = default;
	};

	Server& server_;
	wlr_layer_surface_v1* layerSurface_{};
	wlr_scene_layer_surface_v1* sceneLayerSurface_{};
	std::unique_ptr<LauncherCapture> launcher_;
	bool mapped_{false};
	// Inputs of the last configure already traced. Empty until the first
	// configure, so the trace fires once at startup and then only on change.
	std::optional<ConfigureSnapshot> lastTraced_{};
	SignalListener commitListener_;
	SignalListener mapListener_;
	SignalListener unmapListener_;
	SignalListener destroyListener_;
	// The layer surface keeps a raw wlr_output pointer; it must be closed
	// before that output goes away (e.g. on a VT switch).
	SignalListener outputDestroyListener_;
};

} // namespace pane
