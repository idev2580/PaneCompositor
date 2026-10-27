#pragma once

#include "pane/SignalListener.hpp"
#include "pane/Wlroots.hpp"

#include <cstdint>
#include <memory>
#include <optional>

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
	[[nodiscard]] bool mapped() const noexcept { return mapped_; }
	void configure(const wlr_box& fullArea, wlr_box& usableArea);

private:
	LayerSurface(Server& server, wlr_layer_surface_v1* layerSurface) noexcept;
	bool initialize();

	static void handleCommit(wl_listener* listener, void* data);
	static void handleMap(wl_listener* listener, void* data);
	static void handleUnmap(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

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
		int usableX{};
		int usableY{};
		int usableWidth{};
		int usableHeight{};
		bool operator==(const ConfigureSnapshot&) const = default;
	};

	Server& server_;
	wlr_layer_surface_v1* layerSurface_{};
	wlr_scene_layer_surface_v1* sceneLayerSurface_{};
	bool mapped_{};
	// Inputs of the last configure already traced. Empty until the first
	// configure, so the trace fires once at startup and then only on change.
	std::optional<ConfigureSnapshot> lastTraced_{};
	SignalListener commitListener_;
	SignalListener mapListener_;
	SignalListener unmapListener_;
	SignalListener destroyListener_;
};

} // namespace pane
