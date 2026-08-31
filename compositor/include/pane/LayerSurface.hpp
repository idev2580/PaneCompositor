#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_layer_surface_v1;
struct wlr_scene_layer_surface_v1;
struct wlr_surface;

namespace pane {

class Server;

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

private:
	LayerSurface(Server& server, wlr_layer_surface_v1* layerSurface) noexcept;
	bool initialize();
	void configure();

	static void handleCommit(wl_listener* listener, void* data);
	static void handleMap(wl_listener* listener, void* data);
	static void handleUnmap(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_layer_surface_v1* layerSurface_{};
	wlr_scene_layer_surface_v1* sceneLayerSurface_{};
	SignalListener commitListener_;
	SignalListener mapListener_;
	SignalListener unmapListener_;
	SignalListener destroyListener_;
};

} // namespace pane
