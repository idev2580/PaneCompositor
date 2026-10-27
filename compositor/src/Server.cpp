#include "pane/Server.hpp"

#include "pane/Cursor.hpp"
#include "pane/Keyboard.hpp"
#include "pane/LayerSurface.hpp"
#include "pane/Output.hpp"
#include "pane/Placement.hpp"
#include "pane/Pointer.hpp"
#include "pane/ShellProcess.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>
#include <csignal>
#include <cstdlib>

namespace pane {
namespace {

template <typename T>
void eraseOwned(std::list<std::unique_ptr<T>>& items, T& target) {
	const auto iterator = std::find_if(items.begin(), items.end(),
		[&target](const auto& item) { return item.get() == &target; });
	if (iterator != items.end()) {
		items.erase(iterator);
	}
}

} // namespace

Server::Server() noexcept
	: newOutputListener_{this, &Server::handleNewOutput},
	  newInputListener_{this, &Server::handleNewInput},
	  newToplevelListener_{this, &Server::handleNewToplevel},
	  newLayerSurfaceListener_{this, &Server::handleNewLayerSurface},
	  requestSelectionListener_{this, &Server::handleRequestSelection} {}

std::unique_ptr<Server> Server::create() {
	auto server = std::unique_ptr<Server>{new Server{}};
	return server->initialize() ? std::move(server) : nullptr;
}

bool Server::initialize() {
	display_ = wl_display_create();
	if (!display_) {
		return false;
	}
	eventLoop_ = wl_display_get_event_loop(display_);
	sigintSource_ = wl_event_loop_add_signal(eventLoop_, SIGINT,
		&Server::handleTerminateSignal, this);
	sigtermSource_ = wl_event_loop_add_signal(eventLoop_, SIGTERM,
		&Server::handleTerminateSignal, this);
	if (!sigintSource_ || !sigtermSource_) {
		return false;
	}

	backend_ = wlr_backend_autocreate(eventLoop_, nullptr);
	if (!backend_) {
		return false;
	}
	renderer_ = wlr_renderer_autocreate(backend_);
	if (!renderer_ || !wlr_renderer_init_wl_display(renderer_, display_)) {
		return false;
	}
	allocator_ = wlr_allocator_autocreate(backend_, renderer_);
	if (!allocator_ || !createProtocolGlobals()) {
		return false;
	}

	outputLayout_ = wlr_output_layout_create(display_);
	scene_ = wlr_scene_create();
	if (!outputLayout_ || !scene_) {
		return false;
	}
	// Direct scan-out needs a single output-sized scene entry, which cannot
	// happen with the always-visible TopBar. Keep it off so backends do not
	// log a failed scan-out probe ("Primary buffer size mismatch") on frames
	// showing only shell surfaces. (WLR_PRIVATE is a plain member name, not
	// a macro; there is no public setter in wlroots 0.20.)
	scene_->WLR_PRIVATE.direct_scanout = false;
	backgroundLayer_ = wlr_scene_tree_create(&scene_->tree);
	bottomLayer_ = wlr_scene_tree_create(&scene_->tree);
	viewTree_ = wlr_scene_tree_create(&scene_->tree);
	topLayer_ = wlr_scene_tree_create(&scene_->tree);
	overlayLayer_ = wlr_scene_tree_create(&scene_->tree);
	if (!backgroundLayer_ || !bottomLayer_ || !viewTree_ || !topLayer_ ||
			!overlayLayer_) {
		return false;
	}
	sceneOutputLayout_ = wlr_scene_attach_output_layout(scene_, outputLayout_);
	if (!sceneOutputLayout_) {
		return false;
	}

	seat_ = wlr_seat_create(display_, "seat0");
	if (!seat_) {
		return false;
	}
	cursor_ = Cursor::create(*this);
	shellProcess_ = ShellProcess::create(*this);
	if (!cursor_ || !shellProcess_) {
		return false;
	}

	newOutputListener_.connect(backend_->events.new_output);
	newInputListener_.connect(backend_->events.new_input);
	newToplevelListener_.connect(xdgShell_->events.new_toplevel);
	newLayerSurfaceListener_.connect(layerShell_->events.new_surface);
	requestSelectionListener_.connect(seat_->events.request_set_selection);
	return true;
}

bool Server::createProtocolGlobals() {
	compositor_ = wlr_compositor_create(display_, 6, renderer_);
	subcompositor_ = wlr_subcompositor_create(display_);
	dataDeviceManager_ = wlr_data_device_manager_create(display_);
	xdgShell_ = wlr_xdg_shell_create(display_, 6);
	layerShell_ = wlr_layer_shell_v1_create(display_, 5);
	return compositor_ && subcompositor_ && dataDeviceManager_ && xdgShell_ &&
		layerShell_;
}

Server::~Server() {
	terminate();
	shellProcess_.reset();
	if (display_) {
		wl_display_destroy_clients(display_);
	}

	newOutputListener_.disconnect();
	newInputListener_.disconnect();
	newToplevelListener_.disconnect();
	newLayerSurfaceListener_.disconnect();
	requestSelectionListener_.disconnect();
	if (sigintSource_) {
		wl_event_source_remove(sigintSource_);
		sigintSource_ = nullptr;
	}
	if (sigtermSource_) {
		wl_event_source_remove(sigtermSource_);
		sigtermSource_ = nullptr;
	}

	if (backend_) {
		wlr_backend_destroy(backend_);
		backend_ = nullptr;
	}
	outputs_.clear();
	pointers_.clear();
	keyboards_.clear();
	views_.clear();
	layerSurfaces_.clear();
	cursor_.reset();

	if (scene_) {
		wlr_scene_node_destroy(&scene_->tree.node);
		scene_ = nullptr;
	}
	if (outputLayout_) {
		wlr_output_layout_destroy(outputLayout_);
		outputLayout_ = nullptr;
	}
	if (seat_) {
		wlr_seat_destroy(seat_);
		seat_ = nullptr;
	}
	if (allocator_) {
		wlr_allocator_destroy(allocator_);
		allocator_ = nullptr;
	}
	if (renderer_) {
		wlr_renderer_destroy(renderer_);
		renderer_ = nullptr;
	}
	if (display_) {
		wl_display_destroy(display_);
		display_ = nullptr;
	}
}

bool Server::run() {
	const char* socket = wl_display_add_socket_auto(display_);
	if (!socket) {
		wlr_log(WLR_ERROR, "Failed to create a Wayland socket");
		return false;
	}
	if (!wlr_backend_start(backend_)) {
		wlr_log(WLR_ERROR, "Failed to start the wlroots backend");
		return false;
	}
	if (::setenv("WAYLAND_DISPLAY", socket, 1) != 0) {
		wlr_log(WLR_ERROR, "Failed to export WAYLAND_DISPLAY");
		return false;
	}
	if (::setenv("GDK_BACKEND", "wayland", 1) != 0) {
		wlr_log(WLR_ERROR, "Failed to select the Wayland GDK backend");
		return false;
	}
	if (!shellProcess_->start()) {
		return false;
	}
	wlr_log(WLR_INFO, "PaneCompositor is running on WAYLAND_DISPLAY=%s",
		socket);
	wl_display_run(display_);
	return true;
}

wlr_scene_tree* Server::layerTree(std::uint32_t layer) const noexcept {
	switch (layer) {
	case ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND:
		return backgroundLayer_;
	case ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM:
		return bottomLayer_;
	case ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY:
		return overlayLayer_;
	case ZWLR_LAYER_SHELL_V1_LAYER_TOP:
	default:
		return topLayer_;
	}
}

void Server::terminate() noexcept {
	if (display_) {
		wl_display_terminate(display_);
	}
}

void Server::updateSeatCapabilities() noexcept {
	std::uint32_t capabilities = 0;
	if (!pointers_.empty()) {
		capabilities |= WL_SEAT_CAPABILITY_POINTER;
	}
	if (!keyboards_.empty()) {
		capabilities |= WL_SEAT_CAPABILITY_KEYBOARD;
	}
	wlr_seat_set_capabilities(seat_, capabilities);
}

void Server::focusSurface(wlr_surface* surface) {
	if (!surface) {
		return;
	}
	wlr_surface* root = wlr_surface_get_root_surface(surface);
	if (wlr_layer_surface_v1* layer =
			wlr_layer_surface_v1_try_from_wlr_surface(root)) {
		if (layer->current.keyboard_interactive ==
				ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE) {
			return;
		}
	}

	wlr_surface* previous = seat_->keyboard_state.focused_surface;
	if (previous == surface) {
		return;
	}
	if (View* previousView = viewForSurface(previous)) {
		wlr_xdg_toplevel_set_activated(previousView->toplevel(), false);
	}
	if (wlr_keyboard* keyboard = wlr_seat_get_keyboard(seat_)) {
		wlr_seat_keyboard_notify_enter(seat_, surface, keyboard->keycodes,
			keyboard->num_keycodes, &keyboard->modifiers);
	} else {
		wlr_keyboard_modifiers modifiers{};
		wlr_seat_keyboard_notify_enter(seat_, surface, nullptr, 0,
			&modifiers);
	}
}

View* Server::viewForSurface(wlr_surface* surface) const noexcept {
	if (!surface) {
		return nullptr;
	}
	wlr_surface* root = wlr_surface_get_root_surface(surface);
	for (const auto& view : views_) {
		if (view->toplevel()->base->surface == root) {
			return view.get();
		}
	}
	return nullptr;
}

void Server::focusNext(View* current) {
	bool afterCurrent = current == nullptr;
	for (const auto& view : views_) {
		if (afterCurrent && view.get() != current && view->mapped()) {
			view->focus(view->toplevel()->base->surface);
			return;
		}
		if (view.get() == current) {
			afterCurrent = true;
		}
	}
	for (const auto& view : views_) {
		if (view.get() == current) {
			break;
		}
		if (view->mapped()) {
			view->focus(view->toplevel()->base->surface);
			return;
		}
	}
	wlr_seat_keyboard_notify_clear_focus(seat_);
}

void Server::arrangeLayers(wlr_output* output) {
	Output* target = outputFor(output);
	if (!output || !target) {
		return;
	}
	wlr_box fullArea{};
	wlr_output_layout_get_box(outputLayout_, output, &fullArea);
	wlr_box usable = fullArea;
	// Outermost first: exclusive-zero panels keep full-area positioning
	// while exclusive bars shrink what remains for views.
	constexpr std::uint32_t layerOrder[] = {
		ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY,
		ZWLR_LAYER_SHELL_V1_LAYER_TOP,
		ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM,
		ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND,
	};
	for (std::uint32_t layer : layerOrder) {
		for (const auto& surface : layerSurfaces_) {
			wlr_layer_surface_v1* state = surface->surface();
			if (!state || state->output != output ||
					state->current.layer != layer) {
				continue;
			}
			if (surface->mapped()) {
				surface->configure(fullArea, usable);
			} else {
				// Unmapped surfaces still need sizing configures before
				// their first map, but must not consume usable area.
				wlr_box scratch = usable;
				surface->configure(fullArea, scratch);
			}
		}
	}
	target->setUsableArea(usable);
}

wlr_box Server::usableArea(wlr_output* output) const {
	if (output) {
		if (Output* target = outputFor(output)) {
			return target->usableArea();
		}
		wlr_box fullArea{};
		wlr_output_layout_get_box(outputLayout_, output, &fullArea);
		return fullArea;
	}
	return wlr_box{};
}

void Server::placeView(View& view) {
	const auto [cursorX, cursorY] = cursor_->position();
	wlr_output* target =
		wlr_output_layout_output_at(outputLayout_, cursorX, cursorY);
	if (!target) {
		target = wlr_output_layout_get_center_output(outputLayout_);
	}
	const wlr_box usable = usableArea(target);
	const wlr_box geometry = view.toplevel()->base->geometry;
	const Point position = initialViewPosition(usable, geometry.width,
		geometry.height, placementCount_++);
	wlr_scene_node_set_position(&view.sceneTree()->node,
		position.x - geometry.x, position.y - geometry.y);
}

Output* Server::outputFor(wlr_output* output) const noexcept {
	if (!output) {
		return nullptr;
	}
	for (const auto& item : outputs_) {
		if (item->wlrOutput() == output) {
			return item.get();
		}
	}
	return nullptr;
}

void Server::removeOutput(Output& output) { eraseOwned(outputs_, output); }
void Server::removeView(View& view) { eraseOwned(views_, view); }
void Server::removePointer(Pointer& pointer) {
	eraseOwned(pointers_, pointer);
	updateSeatCapabilities();
}
void Server::removeKeyboard(Keyboard& keyboard) {
	eraseOwned(keyboards_, keyboard);
	updateSeatCapabilities();
}
void Server::removeLayerSurface(LayerSurface& surface) {
	eraseOwned(layerSurfaces_, surface);
}

void Server::handleNewOutput(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	auto output = Output::create(server, static_cast<wlr_output*>(data));
	if (!output) {
		wlr_log(WLR_ERROR, "Failed to configure a new output");
		return;
	}
	server.outputs_.push_back(std::move(output));
}

void Server::handleNewInput(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	auto* device = static_cast<wlr_input_device*>(data);
	if (device->type == WLR_INPUT_DEVICE_KEYBOARD) {
		auto keyboard = Keyboard::create(server, device);
		if (keyboard) {
			server.keyboards_.push_back(std::move(keyboard));
			server.updateSeatCapabilities();
		} else {
			wlr_log(WLR_ERROR, "Failed to configure keyboard %s",
				device->name ? device->name : "(unnamed)");
		}
	} else if (device->type == WLR_INPUT_DEVICE_POINTER) {
		auto pointer = Pointer::create(server, device);
		if (pointer) {
			server.pointers_.push_back(std::move(pointer));
			server.updateSeatCapabilities();
		} else {
			wlr_log(WLR_ERROR, "Failed to configure pointer %s",
				device->name ? device->name : "(unnamed)");
		}
	} else {
		wlr_log(WLR_INFO, "Ignoring unsupported input device %s",
			device->name ? device->name : "(unnamed)");
	}
}

void Server::handleNewToplevel(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	auto view = View::create(server, static_cast<wlr_xdg_toplevel*>(data));
	if (view) {
		server.views_.push_back(std::move(view));
	} else {
		wlr_log(WLR_ERROR, "Failed to create an XDG toplevel view");
	}
}

void Server::handleNewLayerSurface(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	auto* wlrSurface = static_cast<wlr_layer_surface_v1*>(data);
	auto surface = LayerSurface::create(server, wlrSurface);
	if (!surface) {
		wlr_log(WLR_ERROR, "Failed to create a layer surface");
		wlr_layer_surface_v1_destroy(wlrSurface);
		return;
	}
	server.layerSurfaces_.push_back(std::move(surface));
}

void Server::handleRequestSelection(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	auto* event = static_cast<wlr_seat_request_set_selection_event*>(data);
	wlr_seat_set_selection(server.seat_, event->source, event->serial);
}

int Server::handleTerminateSignal(int signalNumber, void* data) {
	static_cast<void>(signalNumber);
	static_cast<Server*>(data)->terminate();
	return 0;
}

} // namespace pane
