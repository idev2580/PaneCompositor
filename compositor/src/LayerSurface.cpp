#include "pane/LayerSurface.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

LayerSurface::LayerSurface(Server& server,
		wlr_layer_surface_v1* layerSurface) noexcept
	: server_{server}, layerSurface_{layerSurface},
	  commitListener_{this, &LayerSurface::handleCommit},
	  mapListener_{this, &LayerSurface::handleMap},
	  unmapListener_{this, &LayerSurface::handleUnmap},
	  destroyListener_{this, &LayerSurface::handleDestroy} {}

std::unique_ptr<LayerSurface> LayerSurface::create(Server& server,
		wlr_layer_surface_v1* layerSurface) {
	auto surface = std::unique_ptr<LayerSurface>{
		new LayerSurface{server, layerSurface}};
	return surface->initialize() ? std::move(surface) : nullptr;
}

bool LayerSurface::initialize() {
	if (!layerSurface_->output) {
		layerSurface_->output = wlr_output_layout_get_center_output(
			server_.outputLayout());
	}
	if (!layerSurface_->output) {
		wlr_log(WLR_ERROR, "Cannot place layer surface without an output");
		return false;
	}

	sceneLayerSurface_ = wlr_scene_layer_surface_v1_create(
		server_.layerTree(layerSurface_->pending.layer), layerSurface_);
	if (!sceneLayerSurface_) {
		return false;
	}
	commitListener_.connect(layerSurface_->surface->events.commit);
	mapListener_.connect(layerSurface_->surface->events.map);
	unmapListener_.connect(layerSurface_->surface->events.unmap);
	destroyListener_.connect(layerSurface_->events.destroy);
	return true;
}

LayerSurface::~LayerSurface() {
	commitListener_.disconnect();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	destroyListener_.disconnect();
	if (sceneLayerSurface_) {
		wlr_scene_node_destroy(&sceneLayerSurface_->tree->node);
		sceneLayerSurface_ = nullptr;
	}
}

bool LayerSurface::owns(wlr_surface* surface) const noexcept {
	return layerSurface_ && surface &&
		wlr_surface_get_root_surface(surface) == layerSurface_->surface;
}

void LayerSurface::configure(const wlr_box& fullArea,
		wlr_box& usableArea) {
	if (!sceneLayerSurface_ || !layerSurface_->output) {
		return;
	}
	wlr_scene_tree* targetLayer =
		server_.layerTree(layerSurface_->current.layer);
	if (sceneLayerSurface_->tree->node.parent != targetLayer) {
		wlr_scene_node_reparent(&sceneLayerSurface_->tree->node, targetLayer);
	}
	// Traces the client request vs. the sent configure, but only when the
	// inputs change, so steady-state frames stay quiet.
	const ConfigureSnapshot snapshot{
		layerSurface_->current.desired_width,
		layerSurface_->current.desired_height, layerSurface_->current.anchor,
		layerSurface_->current.actual_width,
		layerSurface_->current.actual_height, fullArea.x, fullArea.y,
		fullArea.width, fullArea.height, usableArea.x, usableArea.y,
		usableArea.width, usableArea.height};
	if (!lastTraced_ || *lastTraced_ != snapshot) {
		wlr_log(WLR_DEBUG,
			"Configuring layer surface: desired=%ux%u anchor=%u "
			"actual=%ux%u area=(%d,%d %dx%d) usable=(%d,%d %dx%d)",
			snapshot.desiredWidth, snapshot.desiredHeight, snapshot.anchor,
			snapshot.actualWidth, snapshot.actualHeight, snapshot.areaX,
			snapshot.areaY, snapshot.areaWidth, snapshot.areaHeight,
			snapshot.usableX, snapshot.usableY, snapshot.usableWidth,
			snapshot.usableHeight);
		lastTraced_ = snapshot;
	}
	wlr_scene_layer_surface_v1_configure(sceneLayerSurface_, &fullArea,
		&usableArea);
}

void LayerSurface::handleCommit(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	surface.server_.arrangeLayers(surface.layerSurface_->output);
}

void LayerSurface::handleMap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	surface.mapped_ = true;
	surface.server_.arrangeLayers(surface.layerSurface_->output);
	if (surface.layerSurface_->current.keyboard_interactive !=
			ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
		surface.server_.focusSurface(surface.layerSurface_->surface);
	}
}

void LayerSurface::handleUnmap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	surface.mapped_ = false;
	surface.server_.arrangeLayers(surface.layerSurface_->output);
	if (surface.owns(
			surface.server_.seat()->keyboard_state.focused_surface)) {
		surface.server_.focusNext(nullptr);
	}
}

void LayerSurface::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	Server& server = surface.server_;
	wlr_output* output =
		surface.layerSurface_ ? surface.layerSurface_->output : nullptr;
	// Exclude from the arrangement before leaving the server list.
	surface.mapped_ = false;
	server.arrangeLayers(output);
	// The scene helper destroys its tree from the same layer-surface signal.
	surface.sceneLayerSurface_ = nullptr;
	surface.layerSurface_ = nullptr;
	server.removeLayerSurface(surface);
}

} // namespace pane
