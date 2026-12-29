// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Server.hpp"

#include "pane/BusWait.hpp"
#include "pane/Cursor.hpp"
#include "pane/DisplayDbus.hpp"
#include "pane/EisInputBridge.hpp"
#include "pane/EisServer.hpp"
#include "pane/EventLoopMonitor.hpp"
#include "pane/FallbackKeyboard.hpp"
#include "pane/InputDbus.hpp"
#include "pane/InputManager.hpp"
#include "pane/InputMethodProcess.hpp"
#include "pane/InputMethodRelay.hpp"
#include "pane/Keyboard.hpp"
#include "pane/LayerSurface.hpp"
#include "pane/LockscreenProcess.hpp"
#include "pane/OskProcess.hpp"
#include "pane/Output.hpp"
#include "pane/Pointer.hpp"
#include "pane/Popup.hpp"
#include "pane/PolkitAgentProcess.hpp"
#include "pane/PortalEnvironment.hpp"
#include "pane/PortalProcess.hpp"
#include "pane/ScreencopyAccess.hpp"
#include "pane/SecurityContext.hpp"
#include "pane/ToplevelCapture.hpp"
#include "pane/VirtualPointerManager.hpp"
#include "pane/XdgView.hpp"
#include "pane/XwaylandManager.hpp"
#include "pane/Shortcuts.hpp"
#include "pane/PowerDbus.hpp"
#include "pane/PowerManager.hpp"
#include "pane/Switch.hpp"
#include "pane/ScreenOffLock.hpp"
#include "pane/SessionLock.hpp"
#include "pane/SettingsDaemonProcess.hpp"
#include "pane/ShellProcess.hpp"
#include "pane/SleepLock.hpp"
#include "pane/TestInput.hpp"
#include "pane/View.hpp"
#include "pane/Touch.hpp"
#include "pane/TouchMapper.hpp"
#include "pane/Wlroots.hpp"

#include <xkbcommon/xkbcommon.h>

#include <algorithm>
#include <csignal>
#include <cstdlib>
#include <sys/wait.h>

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
	: outputLayoutChangeListener_{this, &Server::handleOutputLayoutChange},
	  newOutputListener_{this, &Server::handleNewOutput},
	  newInputListener_{this, &Server::handleNewInput},
	  newToplevelListener_{this, &Server::handleNewToplevel},
	  newPopupListener_{this, &Server::handleNewPopup},
	  newLayerSurfaceListener_{this, &Server::handleNewLayerSurface},
	  keyboardFocusListener_{this, &Server::handleKeyboardFocusChange},
	  requestSelectionListener_{this, &Server::handleRequestSelection},
	  saveSessionOutputsListener_{this, &Server::saveSessionOutputs},
	  sessionActiveListener_{this, &Server::handleSessionActive} {}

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

	backend_ = wlr_backend_autocreate(eventLoop_, &session_);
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
	securityContext_ = std::make_unique<SecurityContext>(display_);
	if (!securityContext_->valid()) {
		return false;
	}
	screencopyAccess_ = std::make_unique<ScreencopyAccess>(display_,
		screencopyManager_, extImageCopyCaptureManager_,
		extOutputCaptureSourceManager_);
	toplevelCapture_ = ToplevelCapture::create(*this);
	if (!toplevelCapture_) {
		return false;
	}

	outputLayout_ = wlr_output_layout_create(display_);
	scene_ = wlr_scene_create();
	if (!outputLayout_ || !scene_) {
		return false;
	}
	// Exposes per-output names and logical geometry (transform-aware) so
	// clients such as the shell can match outputs by connector name.
	xdgOutputManager_ = wlr_xdg_output_manager_v1_create(display_, outputLayout_);
	if (!xdgOutputManager_) {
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
	unmanagedTree_ = wlr_scene_tree_create(&scene_->tree);
	topLayer_ = wlr_scene_tree_create(&scene_->tree);
	overlayLayer_ = wlr_scene_tree_create(&scene_->tree);
	if (!backgroundLayer_ || !bottomLayer_ || !viewTree_ ||
			!unmanagedTree_ || !topLayer_ || !overlayLayer_) {
		return false;
	}
	outputLayoutChangeListener_.connect(outputLayout_->events.change);
	sceneOutputLayout_ = wlr_scene_attach_output_layout(scene_, outputLayout_);
	if (!sceneOutputLayout_) {
		return false;
	}

	seat_ = wlr_seat_create(display_, "seat0");
	if (!seat_) {
		return false;
	}
	fallbackKeyboard_ = std::make_unique<FallbackKeyboard>();
	xkb_keymap* map = buildKeyboardKeymap();
	if (!map) return false;
	const bool ready = fallbackKeyboard_->setKeymap(map);
	xkb_keymap_unref(map);
	if (!ready) return false;
	cursor_ = Cursor::create(*this);
	shellProcess_ = ShellProcess::create(*this);
	polkitAgent_ = PolkitAgentProcess::create(*this);
	portalProcess_ = PortalProcess::create(*this);
	if (!cursor_ || !shellProcess_ || !polkitAgent_ || !portalProcess_) {
		return false;
	}
	// X11 applications are optional: without Xwayland the compositor runs
	// Wayland clients only.
	xwayland_ = XwaylandManager::create(*this, xwaylandScaleApps_);
	sessionLock_ = SessionLock::create(*this);
	lockscreenProcess_ = LockscreenProcess::create(*this);
	screenOffLock_ = ScreenOffLock::create(*this);
	if (!sessionLock_ || !lockscreenProcess_ || !screenOffLock_) {
		return false;
	}
	// Installed before any client connects, as libwayland requires.
	wl_display_set_global_filter(display_, &Server::filterGlobal, this);
	powerManager_ = std::make_unique<PowerManager>(*this);
	sleepLock_ = SleepLock::create(*this);
	testInput_ = TestInput::create(*this);
	virtualPointerManager_ = VirtualPointerManager::create(*this);
	inputMethodRelay_ = InputMethodRelay::create(*this, true);
	inputMethodProcess_ = InputMethodProcess::create(*this);
	oskProcess_ = OskProcess::create(*this);
	if (!virtualPointerManager_ || !inputMethodRelay_ ||
			!inputMethodProcess_ || !oskProcess_) {
		return false;
	}
	// Register privileged globals blocked for wp_security_context_v1 sandboxes.
	securityContext_->addPrivilegedGlobal(screencopyManager_->global);
	securityContext_->addPrivilegedGlobal(extImageCopyCaptureManager_->global);
	securityContext_->addPrivilegedGlobal(extOutputCaptureSourceManager_->global);
	securityContext_->addPrivilegedGlobal(toplevelCapture_->global());
	securityContext_->addPrivilegedGlobal(virtualPointerManager_->global());
	securityContext_->addPrivilegedGlobal(
		inputMethodRelay_->virtualKeyboardGlobal());
	securityContext_->addPrivilegedGlobal(foreignToplevelManager_->global);
	securityContext_->addPrivilegedGlobal(extForeignToplevelList_->global);
	securityContext_->addPrivilegedGlobal(extDataControlManager_->global);
	securityContext_->addPrivilegedGlobal(wlrDataControlManager_->global);
	updateSeatCapabilities();
	touchMapper_ = std::make_unique<TouchMapper>(*this);
	inputManager_ = std::make_unique<InputManager>();
	shortcuts_ = std::make_unique<Shortcuts>(*this);
	eisServer_ = EisServer::create(*this);
	if (!eisServer_) {
		wlr_log(WLR_ERROR, "Failed to start libeis Emulated Input Server");
		return false;
	}
	// The inputs name is owned before the display one: the settings
	// daemon waits on the display service, which then implies inputs.
	inputDbus_ = InputDbus::create(*this);
	if (!inputDbus_) {
		wlr_log(WLR_INFO, "Continuing without the input D-Bus API");
	}
	// Owned before the display name for the same reason as inputs.
	powerDbus_ = PowerDbus::create(*this);
	if (!powerDbus_) {
		wlr_log(WLR_INFO, "Continuing without the power D-Bus API");
	}
	displayDbus_ = DisplayDbus::create(*this);
	if (!displayDbus_) {
		wlr_log(WLR_INFO, "Continuing without the display D-Bus API");
	}
	if (!SettingsDaemonProcess::disabled()) {
		settingsDaemon_ = SettingsDaemonProcess::create(*this);
		if (!settingsDaemon_) {
			return false;
		}
	}

	if (session_) {
		saveSessionOutputsListener_.connectFirst(session_->events.active);
		sessionActiveListener_.connect(session_->events.active);
	}
	newOutputListener_.connect(backend_->events.new_output);
	newInputListener_.connect(backend_->events.new_input);
	newToplevelListener_.connect(xdgShell_->events.new_toplevel);
	newPopupListener_.connect(xdgShell_->events.new_popup);
	newLayerSurfaceListener_.connect(layerShell_->events.new_surface);
	keyboardFocusListener_.connect(seat_->keyboard_state.events.focus_change);
	requestSelectionListener_.connect(seat_->events.request_set_selection);
	return true;
}

bool Server::createProtocolGlobals() {
	foreignToplevelManager_ = wlr_foreign_toplevel_manager_v1_create(display_);
	compositor_ = wlr_compositor_create(display_, 6, renderer_);
	subcompositor_ = wlr_subcompositor_create(display_);
	viewporter_ = wlr_viewporter_create(display_);
	// Scene surfaces send preferred_scale as the primary output changes.
	if (!wlr_fractional_scale_manager_v1_create(display_, 1)) return false;
	dataDeviceManager_ = wlr_data_device_manager_create(display_);
	xdgShell_ = wlr_xdg_shell_create(display_, 6);
	layerShell_ = wlr_layer_shell_v1_create(display_, 5);
	// wlr-screencopy-unstable-v1 and ext-image-copy-capture-v1: grim(1),
	// wf-recorder, and pane-portal read outputs/toplevels through them.
	screencopyManager_ = wlr_screencopy_manager_v1_create(display_);
	extImageCopyCaptureManager_ =
		wlr_ext_image_copy_capture_manager_v1_create(display_, 1);
	extOutputCaptureSourceManager_ =
		wlr_ext_output_image_capture_source_manager_v1_create(display_, 1);
	extForeignToplevelList_ =
		wlr_ext_foreign_toplevel_list_v1_create(display_, 1);
	extDataControlManager_ =
		wlr_ext_data_control_manager_v1_create(display_, 1);
	wlrDataControlManager_ = wlr_data_control_manager_v1_create(display_);
	return foreignToplevelManager_ && compositor_ && subcompositor_ &&
		viewporter_ && dataDeviceManager_ && xdgShell_ && layerShell_ &&
		screencopyManager_ && extImageCopyCaptureManager_ &&
		extOutputCaptureSourceManager_ && extForeignToplevelList_ &&
		extDataControlManager_ && wlrDataControlManager_;
}


Server::~Server() {
	wlr_log(WLR_INFO, "Stopping Pane clients and session processes");
	terminate();
	// Destroys the X11 windows while the views, seat and scene still exist.
	xwayland_.reset();
	displayDbus_.reset();
	eisServer_.reset();
	powerDbus_.reset();
	inputDbus_.reset();
	portalProcess_.reset();
	polkitAgent_.reset();
	oskProcess_.reset();
	inputMethodProcess_.reset();
	settingsDaemon_.reset();
	shellProcess_.reset();
	if (lockscreenProcess_) {
		lockscreenProcess_->stop();
	}
	sleepLock_.reset();
	if (display_) {
		wl_display_destroy_clients(display_);
	}
	inputMethodRelay_.reset();
	virtualPointerManager_.reset();
	toplevelCapture_.reset();
	testInput_.reset();
	screenOffLock_.reset();
	lockscreenProcess_.reset();
	sessionLock_.reset();

	saveSessionOutputsListener_.disconnect();
	sessionActiveListener_.disconnect();
	newOutputListener_.disconnect();
	newInputListener_.disconnect();
	newToplevelListener_.disconnect();
	newPopupListener_.disconnect();
	newLayerSurfaceListener_.disconnect();
	keyboardFocusListener_.disconnect();
	requestSelectionListener_.disconnect();
	if (sigintSource_) {
		wl_event_source_remove(sigintSource_);
		sigintSource_ = nullptr;
	}
	if (sigtermSource_) {
		wl_event_source_remove(sigtermSource_);
		sigtermSource_ = nullptr;
	}

	// Devices destroyed with the backend (key releases, lid switch
	// removal) must not drive power actions any more; this also releases
	// the logind locks and the idle timer.
	if (powerManager_) powerManager_->shutdown();
	wlr_log(WLR_INFO, "Releasing Wayland backend and seat");
	if (backend_) {
		wlr_backend_destroy(backend_);
		backend_ = nullptr;
	}
	outputs_.clear();
	pointers_.clear();
	touches_.clear();
	keyboards_.clear();
	switches_.clear();
	popups_.clear();
	views_.clear();
	layerSurfaces_.clear();
	cursor_.reset();

	if (scene_) {
		wlr_scene_node_destroy(&scene_->tree.node);
		scene_ = nullptr;
	}
	outputLayoutChangeListener_.disconnect();
	if (outputLayout_) {
		wlr_output_layout_destroy(outputLayout_);
		outputLayout_ = nullptr;
	}
	fallbackKeyboard_.reset();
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
	wlr_log(WLR_INFO, "Pane compositor shutdown complete");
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
	// Set before the shell starts so every application it launches can
	// reach Xwayland. Without Xwayland, drop an inherited DISPLAY (e.g. a
	// parent session's when running nested) so X11 clients do not end up
	// outside this compositor.
	if (const char* x11Display = xwayland_ ? xwayland_->displayName() : nullptr) {
		if (::setenv("DISPLAY", x11Display, 1) != 0) {
			wlr_log(WLR_ERROR, "Failed to export DISPLAY");
			return false;
		}
	} else {
		::unsetenv("DISPLAY");
	}
	PortalEnvironment::configure(hasSession());
	// The settings daemon is mandatory infrastructure: every settings
	// consumer (compositor policy, shell chrome) is driven by it, so a
	// daemon that cannot start is fatal. Only an explicit
	// PANE_NO_SETTINGS_DAEMON opt-out runs without one.
	if (settingsDaemon_) {
		// Crashed sessions leave their daemon behind holding the bus
		// name; a fresh compositor must never attach to that zombie.
		// Reclaim the name (stale daemons only, never foreign owners),
		// spawn ours, then verify it owns the name with our PID.
		const pid_t squatter = busNameOwnerPid("org.pane.Settings");
		if (squatter > 0) {
			wlr_log(WLR_INFO,
				"Reclaiming the settings bus name (owned by pid %d)",
				static_cast<int>(squatter));
		}
		if (!reclaimBusName(
				"org.pane.Settings", "pane-settings-daemon", 5000)) {
			wlr_log(WLR_ERROR,
				"Could not free the settings bus name; "
				"refusing to run without settings");
			return false;
		}
		if (!settingsDaemon_->start()) {
			wlr_log(WLR_ERROR,
				"Failed to start the Pane Settings Daemon");
			return false;
		}
		if (!waitForBusName("org.pane.Settings", 5000)) {
			wlr_log(WLR_ERROR,
				"Pane Settings Daemon did not own its bus name; "
				"refusing to run without settings");
			// The event loop is not running yet, so the SIGCHLD
			// handler cannot report the daemon's fate: reap it here
			// to say whether it died and how.
			const pid_t daemonPid = settingsDaemon_->processId();
			int status = 0;
			const pid_t dead = daemonPid > 0
				? ::waitpid(daemonPid, &status, WNOHANG)
				: -1;
			if (dead == daemonPid && WIFEXITED(status)) {
				wlr_log(WLR_ERROR,
					"Settings daemon (pid %d) exited with code %d; "
					"see its error output above",
					static_cast<int>(daemonPid), WEXITSTATUS(status));
			} else if (dead == daemonPid && WIFSIGNALED(status)) {
				wlr_log(WLR_ERROR,
					"Settings daemon (pid %d) killed by signal %d",
					static_cast<int>(daemonPid), WTERMSIG(status));
			} else {
				wlr_log(WLR_ERROR,
					"Settings daemon (pid %d) is alive but owns no bus name",
					static_cast<int>(daemonPid));
			}
			return false;
		}
		if (busNameOwnerPid("org.pane.Settings") !=
			settingsDaemon_->processId()) {
			wlr_log(WLR_ERROR,
				"Settings bus name owned by another instance; "
				"refusing to run without settings");
			return false;
		}
	}
	if (!shellProcess_->start()) {
		return false;
	}
	if (!polkitAgent_->start()) {
		wlr_log(WLR_ERROR,
			"Failed to start the Pane Polkit Agent; actions that need "
			"authentication will be refused");
	}
	if (portalProcess_ && !portalProcess_->start()) {
		wlr_log(WLR_INFO, "Continuing without the Pane Portal backend");
	}
	if (oskProcess_ && !oskProcess_->start()) {
		wlr_log(WLR_INFO, "Continuing without the Pane OSK");
	}
	wlr_log(WLR_INFO, "PaneCompositor is running on WAYLAND_DISPLAY=%s",
		socket);
	EventLoopMonitor monitor{eventLoop_};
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

bool Server::isShellProcess(pid_t pid) const noexcept {
	return pid > 0 && shellProcess_ && shellProcess_->processId() == pid;
}

void Server::terminate() noexcept {
	if (display_) {
		wl_display_terminate(display_);
	}
}

wlr_box Server::placementArea(wlr_output* output) const noexcept {
    wlr_box area{};
    if (!output) {
        if (const Output* primary = primaryOutputName_.empty()
                ? nullptr
                : findOutput(primaryOutputName_)) {
            output = primary->wlrOutput();
        }
        if (!output) {
            output = wlr_output_layout_get_center_output(outputLayout_);
        }
    }
    if (!output) return area;
    wlr_output_layout_get_box(outputLayout_, output, &area);
    int top = 0, bottom = 0, left = 0, right = 0;
    for (const auto& item : layerSurfaces_) {
        auto* layer = item->surface();
        if (!layer || layer->output != output || !layer->surface->mapped) continue;
        const auto& state = layer->current;
        const int zone = state.exclusive_zone;
        if (zone <= 0) continue;
        // Layer surfaces are currently positioned independently against the
        // full output, so overlapping reservations use the largest extent.
        switch (wlr_layer_surface_v1_get_exclusive_edge(layer)) {
        case WLR_EDGE_TOP: top = std::max(top, zone + state.margin.top); break;
        case WLR_EDGE_BOTTOM: bottom = std::max(bottom, zone + state.margin.bottom); break;
        case WLR_EDGE_LEFT: left = std::max(left, zone + state.margin.left); break;
        case WLR_EDGE_RIGHT: right = std::max(right, zone + state.margin.right); break;
        default: break;
        }
    }
    left = std::clamp(left, 0, std::max(0, area.width - 1));
    right = std::clamp(right, 0, std::max(0, area.width - left - 1));
    top = std::clamp(top, 0, std::max(0, area.height - 1));
    bottom = std::clamp(bottom, 0, std::max(0, area.height - top - 1));
    area.x += left;
    area.y += top;
    area.width -= left + right;
    area.height -= top + bottom;
    return area;
}

void Server::setMainColor(MainColor color) {
	if (mainColor_ == color) return;
	mainColor_ = color;
	for (const auto& view : views_) view->refreshColors();
}

void Server::setColorScheme(ColorScheme scheme) {
	if (colorScheme_ == scheme) return;
	colorScheme_ = scheme;
	for (const auto& view : views_) view->refreshColors();
}

void Server::refreshViewLayouts() {
	// Avoid moving windows onto the last remaining monitor or resetting
	// X11 to scale 1 while DRM disconnects and rescans the connectors.
	if (!sessionOutputs_.empty()) return;
	if (cursor_) cursor_->refreshMaximizePreview();
	// Outputs or reservations changed: X11's screen and scale follow first.
	if (xwayland_) xwayland_->refresh();
	for (const auto& view : views_) view->refreshLayout();
}

void Server::updateSeatCapabilities() noexcept {
	std::uint32_t capabilities = 0;
	if (!pointers_.empty()) {
		capabilities |= WL_SEAT_CAPABILITY_POINTER;
	}
	if (!keyboards_.empty()) {
		capabilities |= WL_SEAT_CAPABILITY_KEYBOARD;
	}
	if (!touches_.empty()) {
		capabilities |= WL_SEAT_CAPABILITY_TOUCH;
	}
	// PANE_TEST_INPUT: each wtype/wlrctl run adds and removes its own
	// virtual device. If the capability came and went with it, clients would
	// bind wl_keyboard/wl_pointer only after the first event was sent and
	// lose it. Keep touch available for emulated input on headless seats too.
	if (testInput_) {
		capabilities |= WL_SEAT_CAPABILITY_POINTER |
			WL_SEAT_CAPABILITY_KEYBOARD | WL_SEAT_CAPABILITY_TOUCH;
	}
	// A new client must get a keymap before focus and modifiers, even
	// when the last device to type was a short-lived virtual keyboard.
	if ((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && !wlr_seat_get_keyboard(seat_)) {
		auto* physical = physicalKeyboard();
		wlr_seat_set_keyboard(seat_, physical ? physical : fallbackKeyboard_->device());
	}
	wlr_seat_set_capabilities(seat_, capabilities);
}

void Server::handleKeyboardFocusChange(wl_listener* listener, void*) {
	SignalListener::owner<Server>(listener).syncActiveView();
}

void Server::syncActiveView() {
	// A keyboard grab can reject notify_enter or clear_focus. Publish only
	// the actual seat owner, clearing any previous activation first.
	View* focused = viewForSurface(seat_->keyboard_state.focused_surface);
	for (const auto& view : views_) {
		if (view.get() != focused && view->mapped() && view->active()) {
			view->setActive(false);
		}
	}
	if (focused && focused->mapped() && !focused->active()) {
		focused->setActive(true);
	}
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
	if (sessionLocked()) {
		// Any lock surface may take focus (one per monitor; the user types
		// on the one they touched), nothing else may.
		if (!sessionLock_->ownsSurface(root)) {
			return;
		}
	} else if (wlr_surface* exclusive = exclusiveKeyboardSurface();
		exclusive && root != exclusive) {
		return;
	}
	if (xwayland_ && !xwayland_->acceptsFocus(root)) {
		return;
	}

	wlr_surface* previous = seat_->keyboard_state.focused_surface;
	if (previous == surface) {
		return;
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

std::vector<View*> Server::stackedViews() const {
	std::vector<View*> stacked;
	// Scene children are ordered bottom to top.
	wlr_scene_node* node;
	wl_list_for_each_reverse(node, &viewTree_->children, link) {
		for (const auto& view : views_) {
			if (view->sceneTree() && &view->sceneTree()->node == node) {
				stacked.push_back(view.get());
				break;
			}
		}
	}
	return stacked;
}

View* Server::viewForSurface(wlr_surface* surface) const noexcept {
	if (!surface) {
		return nullptr;
	}
	wlr_surface* root = wlr_surface_get_root_surface(surface);
	while (auto* popup = wlr_xdg_popup_try_from_wlr_surface(root)) {
		if (!popup->parent) return nullptr;
		root = wlr_surface_get_root_surface(popup->parent);
	}
	for (const auto& view : views_) {
		if (view->surface() == root) {
			return view.get();
		}
	}
	return nullptr;
}

wlr_surface* Server::exclusiveKeyboardSurface() const noexcept {
	if (sessionLocked()) {
		return sessionLock_->focusSurface();
	}
	for (const auto& item : layerSurfaces_) {
		const wlr_layer_surface_v1* layer = item->surface();
		if (!layer || !item->mapped()) {
			continue;
		}
		if (layer->current.keyboard_interactive ==
				ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE &&
			(layer->current.layer == ZWLR_LAYER_SHELL_V1_LAYER_TOP ||
				layer->current.layer == ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY)) {
			return layer->surface;
		}
	}
	return nullptr;
}

void Server::focusNext(View* current) {
	if (sessionLocked()) {
		focusSurface(sessionLock_->focusSurface());
		return;
	}
	bool afterCurrent = current == nullptr;
	for (const auto& view : views_) {
		if (afterCurrent && view.get() != current && view->mapped() &&
				!view->minimized()) {
			view->focus(view->surface());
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
		if (view->mapped() && !view->minimized()) {
			view->focus(view->surface());
			return;
		}
	}
	clearFocus();
}

void Server::clearFocus() {
	if (sessionLocked()) {
		focusSurface(sessionLock_->focusSurface());
		return;
	}
	if (wlr_surface* exclusive = exclusiveKeyboardSurface()) {
		focusSurface(exclusive);
		return;
	}
	wlr_seat_keyboard_notify_clear_focus(seat_);
}

bool Server::centerWindow(std::string_view appId, std::string_view title) {
	if (appId.empty()) {
		return false;
	}
	View* target = nullptr;
	View* focused = viewForSurface(seat_->keyboard_state.focused_surface);
	for (const auto& view : views_) {
		if (!view->mapped()) {
			continue;
		}
		const char* id = view->appId();
		const char* name = view->title();
		if (!id || appId != id) {
			continue;
		}
		if (!title.empty() && (!name || title != name)) {
			continue;
		}
		if (!target) {
			target = view.get();
		}
		if (view.get() == focused) {
			target = view.get();
			break;
		}
	}
	if (!target) {
		return false;
	}
	target->centerOnOutput();
	return true;
}

View* Server::findViewById(std::uint64_t id) const noexcept {
	for (const auto& view : views_) {
		if (view->id() == id) {
			return view.get();
		}
	}
	return nullptr;
}

bool Server::activateWindow(std::uint64_t id) {
	View* target = findViewById(id);
	if (!target || !target->mapped()) {
		return false;
	}
	target->setMinimized(false);
	target->focus(target->surface());
	return true;
}

bool Server::moveResizeWindow(
	std::uint64_t id, int x, int y, int width, int height) {
	View* target = findViewById(id);
	if (!target || !target->mapped()) {
		return false;
	}
	if (target->maximizedState()) {
		target->setMaximized(false);
	}
	target->setPosition(x, y);
	if (width > 0 && height > 0) {
		target->requestSize(width, height);
	}
	emitWindowsChanged();
	return true;
}

bool Server::closeWindow(std::uint64_t id) {
	View* target = findViewById(id);
	if (!target || !target->mapped()) {
		return false;
	}
	target->close();
	return true;
}

void Server::emitWindowsChanged() {
	if (displayDbus_) {
		displayDbus_->emitWindowsChanged();
	}
}

std::vector<std::string> Server::outputNames() const {
	std::vector<std::string> names;
	for (const auto& output : outputs_) {
		names.emplace_back(output->name());
	}
	return names;
}

Output* Server::findOutput(std::string_view name) noexcept {
	for (const auto& output : outputs_) {
		if (output->name() == name) {
			return output.get();
		}
	}
	return nullptr;
}

const Output* Server::findOutput(std::string_view name) const noexcept {
	for (const auto& output : outputs_) {
		if (output->name() == name) {
			return output.get();
		}
	}
	return nullptr;
}

bool Server::applyOutput(std::string_view name, const DisplayConfig& config) {
	Output* output = findOutput(name);
	if (!output || !output->apply(config)) {
		return false;
	}
	emitOutputChanged(std::string{name});
	return true;
}

bool Server::setPrimaryOutput(std::string_view name) {
	if (!name.empty() && !findOutput(name)) {
		return false;
	}
	primaryOutputName_ = std::string{name};
	emitOutputChanged(primaryOutputName_);
	return true;
}

void Server::emitOutputsChanged() {
	if (displayDbus_) {
		displayDbus_->emitOutputsChanged();
	}
}

bool Server::changeVt(unsigned vt) {
	if (!session_) {
		return false;
	}
	if (!wlr_session_change_vt(session_, vt)) {
		wlr_log(WLR_ERROR, "Failed to switch to VT %u", vt);
	}
	return true;
}

void Server::toggleLauncher() {
	if (displayDbus_) {
		displayDbus_->emitToggleLauncher();
	}
}

std::vector<TouchDeviceInfo> Server::touchDevices() const {
	return touchMapper_->touchDevices();
}

std::vector<std::string> Server::outputTouch(std::string_view name) const {
	return touchMapper_->outputTouch(name);
}

void Server::setOutputTouch(
	std::string_view name, std::vector<std::string> touches) {
	touchMapper_->setOutputTouch(name, std::move(touches));
	touchMapper_->refresh();
}

void Server::emitTouchDevicesChanged() {
	if (displayDbus_) {
		displayDbus_->emitTouchDevicesChanged();
	}
}

bool Server::tapToClick() const {
	return inputManager_->tapToClick();
}

void Server::setTapToClick(bool enabled) {
	inputManager_->setTapToClick(enabled);
	emitTapToClickChanged();
}

void Server::emitTapToClickChanged() {
	if (inputDbus_) {
		inputDbus_->emitTapToClickChanged();
	}
}

const std::string& Server::virtualKeyboard() const noexcept {
	static const std::string empty;
	return inputMethodProcess_ ? inputMethodProcess_->desktopFile() : empty;
}

bool Server::setVirtualKeyboard(const std::string& desktopPath) {
	if (!inputMethodProcess_) {
		return false;
	}
	if (!inputMethodProcess_->setDesktopFile(desktopPath)) {
		return false;
	}
	emitVirtualKeyboardChanged();
	return true;
}

void Server::emitVirtualKeyboardChanged() {
	if (inputDbus_) {
		inputDbus_->emitVirtualKeyboardChanged();
	}
}

void Server::setOskMode(OskMode mode) {
	if (oskMode_ != mode) {
		oskMode_ = mode;
		if (inputDbus_) {
			inputDbus_->emitOskModeChanged();
		}
	}
	updateOskVisibility();
}

bool Server::hasPhysicalKeyboard() const noexcept {
	for (const auto& keyboard : keyboards_) {
		if (!keyboard->isVirtual()) {
			return true;
		}
	}
	return false;
}

void Server::updateOskVisibility() {
	const bool textActive =
		inputMethodRelay_ && inputMethodRelay_->textInputActive();
	const bool next =
		shouldShowOsk(oskMode_, hasPhysicalKeyboard(), textActive);
	if (oskVisible_ == next) {
		return;
	}
	oskVisible_ = next;
	if (inputDbus_) {
		inputDbus_->emitOskVisibleChanged(oskVisible_);
	}
}

xkb_keymap* Server::buildKeyboardKeymap() const {
	if (xkb_keymap* keymap = KeymapBuilder::build(keyRemaps_)) {
		return keymap;
	}
	wlr_log(WLR_ERROR, "Falling back to default XKB keymap");
	return KeymapBuilder::build({});
}

bool Server::setKeyRemaps(const KeymapBuilder::RemapMap& remaps) {
	xkb_keymap* keymap = KeymapBuilder::build(remaps);
	if (!keymap) {
		wlr_log(WLR_ERROR, "Rejected invalid key remapping configuration");
		return false;
	}
	if (!fallbackKeyboard_->setKeymap(keymap)) {
		xkb_keymap_unref(keymap);
		return false;
	}
	keyRemaps_ = remaps;
	for (const auto& keyboard : keyboards_) {
		if (!keyboard->isVirtual()) {
			keyboard->applyKeymap(keymap);
		}
	}
	xkb_keymap_unref(keymap);
	if (inputMethodRelay_) {
		inputMethodRelay_->refreshGrabKeyboard();
	}
	if (inputDbus_) {
		inputDbus_->emitKeyRemapsChanged();
	}
	return true;
}

void Server::emitMediaKey(const std::string& action) {
	if (inputDbus_) {
		inputDbus_->emitMediaKey(action);
	}
}

wlr_keyboard* Server::physicalKeyboard() const noexcept {
	wlr_keyboard* seatKeyboard = wlr_seat_get_keyboard(seat_);
	for (const auto& keyboard : keyboards_) {
		if (!keyboard->isVirtual() && keyboard->wlrKeyboard() == seatKeyboard) {
			return seatKeyboard;
		}
	}
	for (const auto& keyboard : keyboards_) {
		if (!keyboard->isVirtual() && keyboard->wlrKeyboard()) {
			return keyboard->wlrKeyboard();
		}
	}
	return nullptr;
}

void Server::emitShortcutCaptured(const std::string& key) {
	if (displayDbus_) {
		displayDbus_->emitShortcutCaptured(key);
	}
}

void Server::emitShortcutsChanged() {
	if (displayDbus_) {
		displayDbus_->emitShortcutsChanged();
	}
}

std::vector<Output*> Server::outputList() const {
	std::vector<Output*> result;
	result.reserve(outputs_.size());
	for (const auto& output : outputs_) {
		result.push_back(output.get());
	}
	return result;
}

void Server::cancelTouchInput() {
	cursor_->cancelTouchGrab();
	cursor_->cancelInteractive();
	cancelAllTouches();
}

void Server::resendKeyboardModifiers() {
	if (wlr_keyboard* keyboard = wlr_seat_get_keyboard(seat_)) {
		wlr_seat_keyboard_notify_modifiers(seat_, &keyboard->modifiers);
	}
}

void Server::emitScreenOffChanged(bool off) {
	if (powerDbus_) {
		powerDbus_->emitScreenOffChanged(off);
	}
}

void Server::emitOutputChanged(const std::string& name) {
	if (displayDbus_) {
		displayDbus_->emitOutputChanged(name);
	}
}

void Server::removeOutput(Output& output) {
	eraseOwned(outputs_, output);
	if (sessionLock_) {
		sessionLock_->outputsChanged();
	}
	touchMapper_->refresh();
	emitOutputsChanged();
}
void Server::addView(std::unique_ptr<View> view) {
	views_.push_back(std::move(view));
	// A reclassified Xwayland surface may have mapped before registration.
	if (views_.back()->mapped()) syncActiveView();
}
void Server::removeView(View& view) { eraseOwned(views_, view); }

bool Server::xwaylandScaleApps() const noexcept {
	return xwayland_ ? xwayland_->scaleApps() : xwaylandScaleApps_;
}

void Server::setXwaylandScaleApps(bool scaleApps) {
	const bool changed = xwaylandScaleApps() != scaleApps;
	xwaylandScaleApps_ = scaleApps;
	if (xwayland_) xwayland_->setScaleApps(scaleApps);
	if (changed) emitXwaylandScaleAppsChanged();
}

void Server::emitXwaylandScaleAppsChanged() {
	if (displayDbus_) {
		displayDbus_->emitXwaylandScaleAppsChanged();
	}
}

double Server::surfaceInputScale(wlr_surface* surface) const noexcept {
	return xwayland_ ? xwayland_->inputScale(surface) : 1.0;
}
void Server::removePopup(Popup& popup) { eraseOwned(popups_, popup); }
void Server::removePointer(Pointer& pointer) {
	inputManager_->removeDevice(pointer.device());
	eraseOwned(pointers_, pointer);
	updateSeatCapabilities();
}
void Server::removeTouch(Touch& touch) {
	touchMapper_->removeDevice(touch.device());
	eraseOwned(touches_, touch);
	touchMapper_->refresh();
	updateSeatCapabilities();
	emitTouchDevicesChanged();
}

std::int32_t Server::allocateTouchId() noexcept {
	std::int32_t id;
	do {
		id = static_cast<std::int32_t>(nextTouchId_++ & 0x7fffffffU);
	} while (wlr_seat_touch_get_point(seat_, id));
	return id;
}

void Server::rememberTouchPress(std::uint32_t serial, wlr_seat_client* client,
	std::int32_t seatId, double lx, double ly) noexcept {
	touchPresses_.remember(serial, client, seatId, lx, ly);
}

bool Server::touchPressOrigin(std::uint32_t serial, wlr_seat_client* client,
	double& lx, double& ly, std::int32_t& seatId) const noexcept {
	return touchPresses_.lookup(serial, client, lx, ly, seatId);
}

void Server::noteTouchPoint(std::int32_t seatId, wlr_seat_client* client,
	double lx, double ly) noexcept {
	touchPoints_.note(seatId, client, lx, ly);
}

void Server::forgetTouchPoint(std::int32_t seatId) noexcept {
	touchPoints_.forget(seatId);
}

bool Server::touchPointPosition(
	std::int32_t seatId, double& lx, double& ly) const noexcept {
	return touchPoints_.lookup(seatId, lx, ly);
}

bool Server::soleTouchPoint(std::int32_t& seatId, wlr_seat_client*& client,
	double& lx, double& ly) const noexcept {
	return touchPoints_.sole(seatId, client, lx, ly);
}

void Server::removeKeyboard(Keyboard& keyboard) {
	const bool hadPhysical = hasPhysicalKeyboard();
	const bool active = wlr_seat_get_keyboard(seat_) == keyboard.wlrKeyboard();
	eraseOwned(keyboards_, keyboard);
	if (active) wlr_seat_set_keyboard(seat_, nullptr);
	updateSeatCapabilities();
	const bool nowPhysical = hasPhysicalKeyboard();
	if (nowPhysical != hadPhysical) {
		if (inputDbus_) {
			inputDbus_->emitHasPhysicalKeyboardChanged(nowPhysical);
		}
		updateOskVisibility();
	}
}
void Server::removeSwitch(Switch& device) {
	const bool wasLid = device.isLid();
	eraseOwned(switches_, device);
	const bool lidLeft = std::any_of(switches_.begin(), switches_.end(),
		[](const auto& other) { return other->isLid(); });
	if (wasLid && !lidLeft && powerManager_) {
		// The lid switch goes away on a VT switch and comes back on
		// return; libinput then reports a closed lid again. Treat the
		// lid as open meanwhile so a lid opened elsewhere does not keep
		// the panel dark.
		powerManager_->handleLidSwitch(false);
	}
}
LauncherCapture* Server::launcherCapture() const noexcept {
	if (sessionLocked()) return nullptr;
	for (const auto& layer : layerSurfaces_) {
		if (layer->mapped() && layer->launcher()) return layer->launcher();
	}
	return nullptr;
}

void Server::removeLayerSurface(LayerSurface& surface) {
	eraseOwned(layerSurfaces_, surface);
}

void Server::handleOutputLayoutChange(wl_listener* listener, void*) {
	auto& server = SignalListener::owner<Server>(listener);
	for (const auto& surface : server.layerSurfaces_) surface->configure();
	server.refreshViewLayouts();
	if (server.sessionLock_) {
		server.sessionLock_->outputsChanged();
	}
}

void Server::saveSessionOutputs(wl_listener* listener, void*) {
	auto& server = SignalListener::owner<Server>(listener);
	if (server.session_->active) return;
	// Runs before the DRM session listener destroys the first output.
	server.sessionOutputs_.clear();
	for (const auto& output : server.outputs_) {
		auto* entry = wlr_output_layout_get(server.outputLayout_, output->wlrOutput());
		if (!entry) continue;
		server.sessionOutputs_.push_back({output->info(false), entry->auto_configured});
	}
}

void Server::handleSessionActive(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& server = SignalListener::owner<Server>(listener);
	if (server.powerManager_ && server.session_) {
		server.powerManager_->sessionActiveChanged(server.session_->active);
		if (server.session_->active && !server.sessionOutputs_.empty()) {
			// DRM has finished scanning, including monitors unplugged while away.
			server.sessionOutputs_.clear();
			if (!server.outputs_.empty()) server.refreshViewLayouts();
		}
	}
}

void Server::handleNewOutput(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	auto* wlrOutput = static_cast<wlr_output*>(data);
	// A monitor plugged in while the screens are off stays off: it is
	// created dark instead of being lit and then turned off.
	DisplayConfig restore;
	for (const auto& saved : server.sessionOutputs_) {
		if (saved.matches(wlrOutput->name, wlrOutput->make ? wlrOutput->make : "",
				wlrOutput->model ? wlrOutput->model : "",
				wlrOutput->serial ? wlrOutput->serial : "")) {
			restore = saved.config();
			break;
		}
	}
	auto output = Output::create(server, wlrOutput,
		server.powerManager_->outputShouldBeOff(wlrOutput->name), restore);
	if (!output) {
		wlr_log(WLR_ERROR, "Failed to configure a new output");
		return;
	}
	server.outputs_.push_back(std::move(output));
	// Outputs that could not start dark (no mode list, failed test) are
	// turned off now.
	server.outputs_.back()->setScreenOff(
		server.powerManager_->outputShouldBeOff(wlrOutput->name));
	server.touchMapper_->refresh();
	server.emitOutputsChanged();
}

void Server::handleNewInput(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	server.addInputDevice(static_cast<wlr_input_device*>(data));
}

void Server::addInputDevice(wlr_input_device* device) {
	Server& server = *this;
	if (device->type == WLR_INPUT_DEVICE_KEYBOARD) {
		const bool hadPhysical = hasPhysicalKeyboard();
		auto keyboard = Keyboard::create(server, device);
		if (keyboard) {
			server.keyboards_.push_back(std::move(keyboard));
			server.updateSeatCapabilities();
			const bool nowPhysical = hasPhysicalKeyboard();
			if (nowPhysical != hadPhysical) {
				if (server.inputDbus_) {
					server.inputDbus_->emitHasPhysicalKeyboardChanged(
						nowPhysical);
				}
				server.updateOskVisibility();
			}
		} else {
			wlr_log(WLR_ERROR, "Failed to configure keyboard %s",
				device->name ? device->name : "(unnamed)");
		}
	} else if (device->type == WLR_INPUT_DEVICE_POINTER) {
		auto pointer = Pointer::create(server, device);
		if (pointer) {
			server.pointers_.push_back(std::move(pointer));
			server.inputManager_->addDevice(device);
			server.updateSeatCapabilities();
		} else {
			wlr_log(WLR_ERROR, "Failed to configure pointer %s",
				device->name ? device->name : "(unnamed)");
		}
	} else if (device->type == WLR_INPUT_DEVICE_TOUCH) {
		server.touches_.push_back(Touch::create(server, device));
		server.touchMapper_->addDevice(device);
		server.touchMapper_->refresh();
		server.updateSeatCapabilities();
		server.emitTouchDevicesChanged();
	} else if (device->type == WLR_INPUT_DEVICE_SWITCH) {
		if (auto switchDevice = Switch::create(server, device)) {
			server.switches_.push_back(std::move(switchDevice));
		}
	} else {
		wlr_log(WLR_INFO, "Ignoring unsupported input device %s",
			device->name ? device->name : "(unnamed)");
	}
}

void Server::handleNewPopup(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	server.popups_.push_back(Popup::create(server, static_cast<wlr_xdg_popup*>(data)));
}

void Server::handleNewToplevel(wl_listener* listener, void* data) {
	auto& server = SignalListener::owner<Server>(listener);
	auto view = XdgView::create(server, static_cast<wlr_xdg_toplevel*>(data));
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

bool Server::filterGlobal(const wl_client* client, const wl_global* global,
	void* data) {
	const auto& server = *static_cast<const Server*>(data);
	return (!server.sessionLock_ ||
			server.sessionLock_->allowsGlobal(client, global)) &&
		(!server.xwayland_ ||
			server.xwayland_->allowsGlobal(client, global)) &&
		(!server.securityContext_ ||
			server.securityContext_->allowsGlobal(client, global));
}

void Server::takeScreenshot() {
	if (displayDbus_ && !sessionLocked()) displayDbus_->takeScreenshot();
}

void Server::lockSession() {
	shortcuts().cancelCapture();
	shortcuts().cancelModifierOnly();
	sessionLock_->lock();
	if (!lockscreenProcess_->start()) {
		// The black covers stay; LockscreenProcess retries while locked.
		wlr_log(WLR_ERROR, "pane-lockscreen did not start; retrying");
		lockscreenExited();
	}
}

bool Server::sessionLocked() const noexcept {
	return sessionLock_ && sessionLock_->locked();
}

bool Server::lockShown() const noexcept {
	return sessionLock_ && sessionLock_->lockShown();
}

wl_client* Server::lockscreenClient() const noexcept {
	return lockscreenProcess_ ? lockscreenProcess_->client() : nullptr;
}

void Server::lockscreenExited() {
	if (sessionLock_) {
		sessionLock_->clientGone();
	}
	if (sessionLocked() && lockscreenProcess_) {
		lockscreenProcess_->restartLater();
	}
}

void Server::lockscreenAttached() {
	if (lockscreenProcess_) {
		lockscreenProcess_->attached();
	}
}

void Server::lockscreenDetached() {
	if (lockscreenProcess_) {
		lockscreenProcess_->detached();
	}
}

void Server::lockscreenWorking() {
	if (lockscreenProcess_) {
		lockscreenProcess_->working();
	}
}

void Server::sessionUnlocked() {
	if (lockscreenProcess_) {
		lockscreenProcess_->retire();
	}
}

void Server::emitLockedChanged() {
	if (sessionLocked() && shortcuts_) {
		shortcuts_->cancelCapture();
		shortcuts_->cancelModifierOnly();
	}
	if (displayDbus_) {
		displayDbus_->emitLockedChanged(sessionLocked());
	}
}

void Server::emitLockShown() {
	if (sleepLock_) {
		sleepLock_->lockShown();
	}
}

void Server::restoreFocusAfterUnlock(wlr_surface* previous) {
	if (wlr_surface* exclusive = exclusiveKeyboardSurface()) {
		focusSurface(exclusive);
		return;
	}
	if (View* view = viewForSurface(previous);
		view && view->mapped() && !view->minimized()) {
		view->focus(view->surface());
		return;
	}
	if (previous && !viewForSurface(previous)) {
		focusSurface(previous);
		return;
	}
	clearFocus();
}

void Server::lockAfterScreenOff(bool& enabled,
	std::uint32_t& delaySeconds) const {
	enabled = screenOffLock_->enabled();
	delaySeconds = screenOffLock_->delaySeconds();
}

void Server::setLockAfterScreenOff(bool enabled, std::uint32_t delaySeconds) {
	screenOffLock_->configure(enabled, delaySeconds);
}

void Server::screenOffChanged(bool off) {
	if (screenOffLock_) {
		screenOffLock_->screenOffChanged(off);
	}
}

bool Server::suspendSystem() {
	if (!hasSession()) {
		wlr_log(WLR_INFO, "Skipping system suspend without a seat session");
		return false;
	}
	if (!sleepLock_) {
		wlr_log(WLR_ERROR, "Cannot suspend: system bus unavailable");
		return false;
	}
	return sleepLock_->suspend();
}

std::vector<wlr_output*> Server::layoutOutputs() const {
	std::vector<wlr_output*> result;
	for (const auto& output : outputs_) {
		wlr_output* wlrOutput = output->wlrOutput();
		if (wlrOutput && wlr_output_layout_get(outputLayout_, wlrOutput)) {
			result.push_back(wlrOutput);
		}
	}
	return result;
}

void Server::scheduleFrames() {
	for (const auto& output : outputs_) {
		if (wlr_output* wlrOutput = output->wlrOutput();
			wlrOutput && wlrOutput->enabled) {
			wlr_output_schedule_frame(wlrOutput);
		}
	}
}

void Server::outputFramed(wlr_output* output) {
	if (sessionLock_) {
		sessionLock_->outputFramed(output);
	}
}

void Server::cancelAllTouches() {
	if (eisServer_) eisServer_->bridge().cancelAllTouches();
	for (const auto& touch : touches_) {
		touch->cancelAll();
	}
}

int Server::handleTerminateSignal(int signalNumber, void* data) {
	wlr_log(WLR_INFO, "Received signal %d, exiting Wayland event loop", signalNumber);
	static_cast<Server*>(data)->terminate();
	return 0;
}

} // namespace pane
