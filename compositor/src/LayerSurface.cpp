// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/LayerSurface.hpp"

#include "pane/LauncherCapture.hpp"
#include "pane/Server.hpp"
#include <string_view>
#include "pane/Wlroots.hpp"

namespace pane {

LayerSurface::LayerSurface(Server& server,
		wlr_layer_surface_v1* layerSurface) noexcept
	: server_{server}, layerSurface_{layerSurface},
	  commitListener_{this, &LayerSurface::handleCommit},
	  mapListener_{this, &LayerSurface::handleMap},
	  unmapListener_{this, &LayerSurface::handleUnmap},
	  destroyListener_{this, &LayerSurface::handleDestroy},
	  outputDestroyListener_{this, &LayerSurface::handleOutputDestroy} {}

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
	layerSurface_->data = sceneLayerSurface_->tree;
	commitListener_.connect(layerSurface_->surface->events.commit);
	mapListener_.connect(layerSurface_->surface->events.map);
	unmapListener_.connect(layerSurface_->surface->events.unmap);
	destroyListener_.connect(layerSurface_->events.destroy);
	outputDestroyListener_.connect(layerSurface_->output->events.destroy);
	return true;
}

LayerSurface::~LayerSurface() {
	if (layerSurface_) layerSurface_->data = nullptr;
	commitListener_.disconnect();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	destroyListener_.disconnect();
	outputDestroyListener_.disconnect();
	if (sceneLayerSurface_) {
		wlr_scene_node_destroy(&sceneLayerSurface_->tree->node);
		sceneLayerSurface_ = nullptr;
	}
}

bool LayerSurface::owns(wlr_surface* surface) const noexcept {
	return layerSurface_ && surface &&
		wlr_surface_get_root_surface(surface) == layerSurface_->surface;
}

void LayerSurface::configure() {
	if (!sceneLayerSurface_ || !layerSurface_->output ||
			!layerSurface_->initialized) {
		return;
	}
	wlr_scene_tree* targetLayer =
		server_.layerTree(layerSurface_->current.layer);
	if (sceneLayerSurface_->tree->node.parent != targetLayer) {
		wlr_scene_node_reparent(&sceneLayerSurface_->tree->node, targetLayer);
	}
	wlr_box fullArea{};
	wlr_output_layout_get_box(server_.outputLayout(), layerSurface_->output,
		&fullArea);
	wlr_box usableArea = fullArea;
	// Traces the client request vs. the sent configure, but only when the
	// inputs change, so steady-state frames stay quiet.
	const ConfigureSnapshot snapshot{
		layerSurface_->current.desired_width,
		layerSurface_->current.desired_height, layerSurface_->current.anchor,
		layerSurface_->current.actual_width,
		layerSurface_->current.actual_height, fullArea.x, fullArea.y,
		fullArea.width, fullArea.height};
	if (!lastTraced_ || *lastTraced_ != snapshot) {
		wlr_log(WLR_DEBUG,
			"Configuring layer surface: desired=%ux%u anchor=%u "
			"actual=%ux%u area=(%d,%d %dx%d)",
			snapshot.desiredWidth, snapshot.desiredHeight, snapshot.anchor,
			snapshot.actualWidth, snapshot.actualHeight, snapshot.areaX,
			snapshot.areaY, snapshot.areaWidth, snapshot.areaHeight);
		lastTraced_ = snapshot;
	}
	wlr_scene_layer_surface_v1_configure(sceneLayerSurface_, &fullArea,
		&usableArea);
}

void LayerSurface::handleCommit(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	const wlr_layer_surface_v1* layer = surface.layerSurface_;
	// Every configure makes the client apply it and redraw, and that redraw
	// commits again. Answering each commit therefore made shell panels redraw
	// twice per frame (the extra redraw blocking their UI thread) for as long
	// as they were visible. Only the initial commit and commits that change
	// layer-surface state can change the layout.
	if (!layer->initialized ||
			(!layer->initial_commit && layer->current.committed == 0)) {
		return;
	}
	surface.configure();
	surface.server_.refreshViewLayouts();
}

void LayerSurface::handleMap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	surface.mapped_ = true;
	auto* layer = surface.layerSurface_;
	if (layer->namespace_ && std::string_view{layer->namespace_} == "pane-launcher-panel" &&
			surface.server_.extForeignToplevelList()) {
		pid_t pid{};
		wl_client_get_credentials(wl_resource_get_client(layer->resource), &pid, nullptr, nullptr);
		if (surface.server_.isShellProcess(pid)) {
			surface.launcher_ = std::make_unique<LauncherCapture>(surface.server_,
				*surface.sceneLayerSurface_->tree, *layer->surface, pid);
			surface.server_.emitWindowsChanged();
		}
	}
	surface.server_.refreshViewLayouts();
	if (surface.layerSurface_->current.keyboard_interactive !=
			ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
		surface.server_.focusSurface(surface.layerSurface_->surface);
	}
}

void LayerSurface::handleUnmap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	surface.mapped_ = false;
	if (surface.launcher_) {
		surface.launcher_.reset();
		surface.server_.emitWindowsChanged();
	}
	surface.server_.refreshViewLayouts();
	if (surface.owns(
			surface.server_.seat()->keyboard_state.focused_surface)) {
		surface.server_.clearFocus();
	}
}

void LayerSurface::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	Server& server = surface.server_;
	// The scene helper destroys its tree from the same layer-surface signal.
	surface.sceneLayerSurface_ = nullptr;
	surface.layerSurface_->data = nullptr;
	surface.layerSurface_ = nullptr;
	server.removeLayerSurface(surface);
}

void LayerSurface::handleOutputDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& surface = SignalListener::owner<LayerSurface>(listener);
	// wlroots destroys every output when the session is paused (VT switch)
	// and creates new ones on resume. layer_surface->output would dangle,
	// so close the surface as the layer-shell protocol describes ("The
	// output may have been destroyed"); the client may create a new one.
	// This emits the layer surface's destroy signal, which deletes `surface`.
	surface.outputDestroyListener_.disconnect();
	wlr_log(WLR_INFO, "Closing layer surface: its output was destroyed");
	wlr_layer_surface_v1_destroy(surface.layerSurface_);
}

} // namespace pane
