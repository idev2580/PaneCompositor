#include "pane/Output.hpp"

#include "pane/DisplayModes.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandManager.hpp"

#include <ctime>

namespace pane {

Output::Output(Server& server, wlr_output* wlrOutput) noexcept
	: server_{server}, wlrOutput_{wlrOutput},
	  frameListener_{this, &Output::handleFrame},
	  requestStateListener_{this, &Output::handleRequestState},
	  destroyListener_{this, &Output::handleDestroy} {}

std::unique_ptr<Output> Output::create(Server& server, wlr_output* wlrOutput) {
	auto output = std::unique_ptr<Output>{new Output{server, wlrOutput}};
	return output->initialize() ? std::move(output) : nullptr;
}

bool Output::initialize() {
	if (!wlr_output_init_render(wlrOutput_, server_.allocator(),
			server_.renderer())) {
		return false;
	}
	wlr_output_state state;
	wlr_output_state_init(&state);
	wlr_output_state_set_enabled(&state, true);
	if (auto* mode = wlr_output_preferred_mode(wlrOutput_)) {
		wlr_output_state_set_mode(&state, mode);
	}
	const bool committed = wlr_output_commit_state(wlrOutput_, &state);
	wlr_output_state_finish(&state);
	if (!committed) {
		return false;
	}

	sceneOutput_ = wlr_scene_output_create(server_.scene(), wlrOutput_);
	if (!sceneOutput_) {
		return false;
	}
	auto* layoutOutput = wlr_output_layout_add_auto(server_.outputLayout(),
		wlrOutput_);
	if (!layoutOutput) {
		return false;
	}
	wlr_scene_output_layout_add_output(server_.sceneOutputLayout(),
		layoutOutput, sceneOutput_);
	frameListener_.connect(wlrOutput_->events.frame);
	requestStateListener_.connect(wlrOutput_->events.request_state);
	destroyListener_.connect(wlrOutput_->events.destroy);
	wlr_log(WLR_INFO, "Enabled output %s", wlrOutput_->name);
	return true;
}

Output::~Output() {
	frameListener_.disconnect();
	requestStateListener_.disconnect();
	destroyListener_.disconnect();
	if (sceneOutput_) {
		wlr_scene_output_destroy(sceneOutput_);
		sceneOutput_ = nullptr;
	}
}

const char* Output::name() const noexcept {
	return wlrOutput_ ? wlrOutput_->name : "";
}

DisplayModeList Output::modes() const {
	if (!wlrOutput_) {
		return {};
	}
	return withCurrentModeReport(
		collectModes(&wlrOutput_->modes, wlrOutput_->current_mode),
		wlrOutput_->width, wlrOutput_->height, wlrOutput_->refresh);
}

DisplayInfo Output::info(bool primary) const {
	DisplayInfo result;
	result.primary = primary;
	if (!wlrOutput_) {
		return result;
	}
	result.name = wlrOutput_->name ? wlrOutput_->name : "";
	result.description =
		wlrOutput_->description ? wlrOutput_->description : "";
	result.make = wlrOutput_->make ? wlrOutput_->make : "";
	result.model = wlrOutput_->model ? wlrOutput_->model : "";
	result.serial = wlrOutput_->serial ? wlrOutput_->serial : "";
	result.width = wlrOutput_->width;
	result.height = wlrOutput_->height;
	result.refresh = wlrOutput_->refresh;
	result.scale = wlrOutput_->scale;
	result.transform =
		static_cast<std::uint32_t>(wlrOutput_->transform);
	result.enabled = wlrOutput_->enabled;
	wlr_box box{};
	wlr_output_layout_get_box(server_.outputLayout(), wlrOutput_, &box);
	result.x = box.x;
	result.y = box.y;
	return result;
}

bool Output::apply(const DisplayConfig& config) {
	if (!wlrOutput_) {
		return false;
	}
	wlr_output_state state{};
	wlr_output_state_init(&state);
	if (config.hasEnabled) {
		wlr_output_state_set_enabled(&state, config.enabled);
	}
	if (config.hasMode) {
		struct wlr_output_mode* match = nullptr;
		struct wlr_output_mode* sizeMatch = nullptr;
		struct wlr_output_mode* mode = nullptr;
		wl_list_for_each(mode, &wlrOutput_->modes, link) {
			if (mode->width != config.width ||
					mode->height != config.height) {
				continue;
			}
			if (config.refresh != 0 && mode->refresh != config.refresh) {
				continue;
			}
			if (config.refresh != 0) {
				match = mode;
				break;
			}
			if (mode == wlrOutput_->current_mode) {
				sizeMatch = mode;
				break;
			}
			if (!sizeMatch || (!sizeMatch->preferred && mode->preferred)) {
				sizeMatch = mode;
			}
		}
		if (config.refresh == 0) {
			match = sizeMatch;
		}
		if (match) {
			wlr_output_state_set_mode(&state, match);
		} else {
			wlr_output_state_set_custom_mode(&state, config.width,
				config.height, config.refresh);
		}
	}
	if (config.hasScale) {
		wlr_output_state_set_scale(&state,
			static_cast<float>(config.scale));
	}
	if (config.hasTransform) {
		wlr_output_state_set_transform(&state,
			static_cast<wl_output_transform>(config.transform));
	}
	const bool committed = wlr_output_commit_state(wlrOutput_, &state);
	wlr_output_state_finish(&state);
	if (!committed) {
		return false;
	}
	if (config.hasPosition) {
		wlr_output_layout_add(server_.outputLayout(), wlrOutput_, config.x,
			config.y);
	}
	if (config.hasEnabled) {
		// The X11 scale follows the largest enabled output's scale, and the
		// layout reports no change for enabling or disabling alone.
		if (XwaylandManager* xwayland = server_.xwayland()) xwayland->refresh();
	}
	return true;
}

void Output::handleFrame(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& output = SignalListener::owner<Output>(listener);
	if (!wlr_scene_output_commit(output.sceneOutput_, nullptr)) {
		wlr_log(WLR_ERROR, "Failed to render output %s",
			output.wlrOutput_->name);
		return;
	}
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_scene_output_send_frame_done(output.sceneOutput_, &now);
}

void Output::handleRequestState(wl_listener* listener, void* data) {
	auto& output = SignalListener::owner<Output>(listener);
	auto* event = static_cast<wlr_output_event_request_state*>(data);
	wlr_output_commit_state(output.wlrOutput_, event->state);
}

void Output::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& output = SignalListener::owner<Output>(listener);
	Server& server = output.server_;
	// The output's addon set owns the scene output during this signal.
	output.sceneOutput_ = nullptr;
	output.wlrOutput_ = nullptr;
	server.removeOutput(output);
}

} // namespace pane
