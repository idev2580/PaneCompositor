// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Output.hpp"

#include "pane/Cursor.hpp"
#include "pane/DisplayModes.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandManager.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>

namespace pane {

Output::Output(Server& server, wlr_output* wlrOutput) noexcept
	: server_{server}, wlrOutput_{wlrOutput},
	  detachSceneListener_{this, &Output::detachScene},
	  frameListener_{this, &Output::handleFrame},
	  requestStateListener_{this, &Output::handleRequestState},
	  destroyListener_{this, &Output::handleDestroy} {}

std::unique_ptr<Output> Output::create(Server& server, wlr_output* wlrOutput,
	bool startOff, const DisplayConfig& restore) {
	auto output = std::unique_ptr<Output>{new Output{server, wlrOutput}};
	return output->initialize(startOff, restore) ? std::move(output) : nullptr;
}

bool Output::initialize(bool startOff, const DisplayConfig& restore) {
	if (!wlr_output_init_render(wlrOutput_, server_.allocator(),
			server_.renderer())) {
		return false;
	}
	wlr_output_mode* preferred = wlr_output_preferred_mode(wlrOutput_);
	wlr_output_state state;
	wlr_output_state_init(&state);
	// Restore before adding the output to the layout. Otherwise clients see
	// the preferred mode at scale 1 until the settings daemon catches up.
	bool restoring = restore.hasEnabled;
	if (restoring) {
		fillState(state, restore);
		if (!wlr_output_test_state(wlrOutput_, &state)) {
			wlr_log(WLR_ERROR, "Rejected session mode for %s, using preferred mode",
				wlrOutput_->name);
			wlr_output_state_finish(&state);
			wlr_output_state_init(&state);
			restoring = false;
		}
	}
	if (!restoring) {
		wlr_output_state_set_enabled(&state, true);
		if (preferred) wlr_output_state_set_mode(&state, preferred);
	}
	// Plugged in while the screens are off: keep it dark from the start
	// and enable it with the preferred mode when the screens come on.
	// Outputs without a mode list (nested, headless) are enabled first
	// and turned off afterwards by PowerManager::refreshOutputs.
	const bool startDark = startOff && preferred &&
		wlr_output_test_state(wlrOutput_, &state);
	const bool committed =
		startDark || wlr_output_commit_state(wlrOutput_, &state);
	wlr_output_state_finish(&state);
	if (!committed) {
		return false;
	}
	if (startDark) {
		screenOff_ = true;
		configuredEnabled_ = !restoring || restore.enabled;
		if (restoring) mergePending(restore);
		savedMode_ = preferred;
		savedWidth_ = preferred->width;
		savedHeight_ = preferred->height;
		savedRefresh_ = preferred->refresh;
	}

	sceneOutput_ = wlr_scene_output_create(server_.scene(), wlrOutput_);
	if (!sceneOutput_) {
		return false;
	}
	auto* layoutOutput = restore.hasPosition
		? wlr_output_layout_add(server_.outputLayout(), wlrOutput_, restore.x, restore.y)
		: wlr_output_layout_add_auto(server_.outputLayout(), wlrOutput_);
	if (!layoutOutput) {
		return false;
	}
	wlr_scene_output_layout_add_output(server_.sceneOutputLayout(),
		layoutOutput, sceneOutput_);
	detachSceneListener_.connectFirst(wlrOutput_->events.destroy);
	frameListener_.connect(wlrOutput_->events.frame);
	requestStateListener_.connect(wlrOutput_->events.request_state);
	destroyListener_.connect(wlrOutput_->events.destroy);
	server_.cursor().loadScale(wlrOutput_->scale);
	wlr_log(WLR_INFO, "%s output %s", startDark ? "Added dark" : "Enabled",
		wlrOutput_->name);
	return true;
}

Output::~Output() {
	if (retryTimer_) wl_event_source_remove(retryTimer_);
	detachSceneListener_.disconnect();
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
	if (screenOff_) {
		const DisplayInfo shown = reportedInfo();
		return withCurrentModeReport(
			collectModes(&wlrOutput_->modes,
				pending_.hasMode ? nullptr : savedMode_),
			shown.width, shown.height, shown.refresh);
	}
	return withCurrentModeReport(
		collectModes(&wlrOutput_->modes, wlrOutput_->current_mode),
		wlrOutput_->width, wlrOutput_->height, wlrOutput_->refresh);
}

DisplayInfo Output::reportedInfo() const {
	// While dark, report the configured state (saved values plus
	// settings applied meanwhile), not the temporary disabled state.
	DisplayInfo shown;
	shown.enabled = pending_.hasEnabled ? pending_.enabled : configuredEnabled_;
	shown.width = savedWidth_;
	shown.height = savedHeight_;
	shown.refresh = savedRefresh_;
	shown.scale = wlrOutput_->scale;
	shown.transform = static_cast<std::uint32_t>(wlrOutput_->transform);
	if (pending_.hasMode) {
		shown.width = pending_.width;
		shown.height = pending_.height;
		shown.refresh = pending_.refresh;
	}
	if (pending_.hasScale) {
		shown.scale = pending_.scale;
	}
	if (pending_.hasTransform) {
		shown.transform = pending_.transform;
	}
	return shown;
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
	result.physWidth = wlrOutput_->phys_width;
	result.physHeight = wlrOutput_->phys_height;
	result.refresh = wlrOutput_->refresh;
	result.scale = wlrOutput_->scale;
	result.transform =
		static_cast<std::uint32_t>(wlrOutput_->transform);
	result.enabled = wlrOutput_->enabled;
	if (screenOff_) {
		const DisplayInfo shown = reportedInfo();
		result.enabled = shown.enabled;
		result.width = shown.width;
		result.height = shown.height;
		result.refresh = shown.refresh;
		result.scale = shown.scale;
		result.transform = shown.transform;
	}
	wlr_box box{};
	wlr_output_layout_get_box(server_.outputLayout(), wlrOutput_, &box);
	result.logicalWidth = box.width;
	result.logicalHeight = box.height;
	result.x = box.x;
	result.y = box.y;
	return result;
}

void Output::fillState(wlr_output_state& state,
	const DisplayConfig& config) const {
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
}

void Output::mergePending(const DisplayConfig& config) {
	if (config.hasMode) {
		pending_.hasMode = true;
		pending_.width = config.width;
		pending_.height = config.height;
		pending_.refresh = config.refresh;
	}
	if (config.hasScale) {
		pending_.hasScale = true;
		pending_.scale = config.scale;
	}
	if (config.hasTransform) {
		pending_.hasTransform = true;
		pending_.transform = config.transform;
	}
	if (config.hasEnabled) {
		pending_.hasEnabled = true;
		pending_.enabled = config.enabled;
	}
}

bool Output::apply(const DisplayConfig& config) {
	if (!wlrOutput_) {
		return false;
	}
	if (screenOff_) {
		// Keep the screen dark; setScreenOff(false) commits these.
		// Test them now (as they will be committed) so a setting the
		// screen rejects fails here instead of when it turns back on.
		const DisplayConfig previous = pending_;
		mergePending(config);
		wlr_output_state state{};
		wlr_output_state_init(&state);
		const bool enable = fillWakeState(state);
		const bool valid = !enable || wlr_output_test_state(wlrOutput_, &state);
		wlr_output_state_finish(&state);
		if (!valid) {
			pending_ = previous;
			return false;
		}
	} else {
		wlr_output_state state{};
		wlr_output_state_init(&state);
		fillState(state, config);
		const bool committed = wlr_output_commit_state(wlrOutput_, &state);
		wlr_output_state_finish(&state);
		if (!committed) {
			return false;
		}
	}
	if (config.hasScale && !screenOff_) {
		server_.cursor().loadScale(wlrOutput_->scale);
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

bool Output::setScreenOff(bool off) {
	if (!wlrOutput_ || off == screenOff_) {
		return true;
	}
	if (off) {
		configuredEnabled_ = wlrOutput_->enabled;
		savedMode_ = wlrOutput_->current_mode;
		savedWidth_ = wlrOutput_->width;
		savedHeight_ = wlrOutput_->height;
		savedRefresh_ = wlrOutput_->refresh;
		pending_ = DisplayConfig{};
		if (configuredEnabled_) {
			wlr_output_state state{};
			wlr_output_state_init(&state);
			wlr_output_state_set_enabled(&state, false);
			const bool committed =
				wlr_output_commit_state(wlrOutput_, &state);
			wlr_output_state_finish(&state);
			if (!committed) {
				wlr_log(WLR_ERROR, "Failed to turn off output %s",
					wlrOutput_->name);
				return false;
			}
		}
		screenOff_ = true;
		// A wake modeset must not wait for an old retry deadline.
		if (retryPending_) {
			wl_event_source_timer_update(retryTimer_, 0);
			retryPending_ = false;
		}
		retryDelayMs_ = 0;
		wlr_log(WLR_INFO, "Turned off output %s", wlrOutput_->name);
		return true;
	}
	wlr_output_state state{};
	wlr_output_state_init(&state);
	const bool enable = fillWakeState(state);
	bool committed = wlr_output_commit_state(wlrOutput_, &state);
	wlr_output_state_finish(&state);
	if (!committed && enable) {
		// Fall back to the state before the screen went off.
		wlr_log(WLR_ERROR, "Output %s rejected the settings applied while "
			"dark, restoring the previous mode", wlrOutput_->name);
		const DisplayConfig queued = pending_;
		pending_.hasMode = false;
		wlr_output_state_init(&state);
		fillWakeState(state);
		committed = wlr_output_commit_state(wlrOutput_, &state);
		wlr_output_state_finish(&state);
		if (!committed) {
			pending_ = queued;
		}
	}
	if (!committed) {
		// Stay dark; the next turn-on attempt retries.
		wlr_log(WLR_ERROR, "Failed to turn on output %s", wlrOutput_->name);
		return false;
	}
	screenOff_ = false;
	pending_ = DisplayConfig{};
	savedMode_ = nullptr;
	server_.cursor().loadScale(wlrOutput_->scale);
	if (enable) {
		wlr_output_schedule_frame(wlrOutput_);
	}
	wlr_log(WLR_INFO, "Turned on output %s", wlrOutput_->name);
	return true;
}

bool Output::fillWakeState(wlr_output_state& state) const {
	const bool enable =
		pending_.hasEnabled ? pending_.enabled : configuredEnabled_;
	if (enable) {
		// Restore the mode in use before the screen went off; a mode
		// chosen meanwhile (pending_) overrides it in fillState().
		if (savedMode_) {
			wlr_output_state_set_mode(&state, savedMode_);
		} else if (savedWidth_ > 0 && savedHeight_ > 0) {
			wlr_output_state_set_custom_mode(&state, savedWidth_,
				savedHeight_, savedRefresh_);
		}
	}
	DisplayConfig config = pending_;
	config.hasEnabled = true;
	config.enabled = enable;
	if (!enable) {
		// A disabled output cannot take a mode; it is applied (from the
		// settings) when the output is enabled later.
		config.hasMode = false;
	}
	fillState(state, config);
	return enable;
}

int Output::retryFrame(void* data) {
	auto& output = *static_cast<Output*>(data);
	output.retryPending_ = false;
	if (output.sceneOutput_ && !output.screenOff_ && output.wlrOutput_->enabled) {
		wlr_output_schedule_frame(output.wlrOutput_);
	}
	return 0;
}

void Output::handleFrame(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& output = SignalListener::owner<Output>(listener);
	if (!output.sceneOutput_ || output.screenOff_ || !output.wlrOutput_->enabled ||
			output.retryPending_) {
		return;
	}
	using namespace std::chrono;
	const auto start = steady_clock::now();
	const bool committed = wlr_scene_output_commit(output.sceneOutput_, nullptr);
	const auto elapsed = duration_cast<milliseconds>(steady_clock::now() - start);
	if (elapsed.count() >= 250) {
		wlr_log(WLR_ERROR, "Scene commit on %s took %lld ms", output.wlrOutput_->name,
			static_cast<long long>(elapsed.count()));
	}
	if (!committed) {
		// A failed page flip may never produce another frame event. Avoid
		// retrying at idle-loop speed if the backend stays busy.
		if (!output.retryTimer_) {
			output.retryTimer_ = wl_event_loop_add_timer(output.server_.eventLoop(),
				&Output::retryFrame, &output);
		}
		const int delay = output.retryDelayMs_ == 0 ? 16 :
			std::min(output.retryDelayMs_ * 2, 1000);
		if (!output.retryTimer_ ||
				wl_event_source_timer_update(output.retryTimer_, delay) < 0) {
			wlr_log(WLR_ERROR, "Failed to schedule render retry on %s", output.name());
			return;
		}
		output.retryPending_ = true;
		if (delay != output.retryDelayMs_) {
			wlr_log(WLR_ERROR, "Failed to render output %s, retry in %d ms",
				output.name(), delay);
		}
		output.retryDelayMs_ = delay;
		return;
	}
	if (output.retryDelayMs_) {
		wlr_log(WLR_INFO, "Scene commit recovered on %s", output.name());
		output.retryDelayMs_ = 0;
	}
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_scene_output_send_frame_done(output.sceneOutput_, &now);
	output.server_.outputFramed(output.wlrOutput_);
}

void Output::handleRequestState(wl_listener* listener, void* data) {
	auto& output = SignalListener::owner<Output>(listener);
	auto* event = static_cast<wlr_output_event_request_state*>(data);
	if (output.screenOff_) {
		// A backend request (e.g. the nested window resized) must not
		// light up a screen that the power settings turned off. Keep
		// its size for when the screen comes back on.
		const wlr_output_state& request = *event->state;
		if ((request.committed & WLR_OUTPUT_STATE_MODE) != 0) {
			if (request.mode_type == WLR_OUTPUT_STATE_MODE_FIXED &&
				request.mode) {
				output.savedMode_ = request.mode;
				output.savedWidth_ = request.mode->width;
				output.savedHeight_ = request.mode->height;
				output.savedRefresh_ = request.mode->refresh;
			} else if (request.mode_type == WLR_OUTPUT_STATE_MODE_CUSTOM) {
				output.savedMode_ = nullptr;
				output.savedWidth_ = request.custom_mode.width;
				output.savedHeight_ = request.custom_mode.height;
				output.savedRefresh_ = request.custom_mode.refresh;
			}
			output.pending_.hasMode = false;
		}
		return;
	}
	wlr_output_commit_state(output.wlrOutput_, event->state);
}

void Output::detachScene(wl_listener* listener, void*) {
	auto& output = SignalListener::owner<Output>(listener);
	// Layout changes and layer removal can uncover a surface. Prevent a
	// new wl_surface.enter (and bind listener) on the disappearing output.
	wlr_log(WLR_INFO, "Removing scene output %s before layout cleanup", output.name());
	output.frameListener_.disconnect();
	wlr_scene_output_destroy(output.sceneOutput_);
	output.sceneOutput_ = nullptr;
}

void Output::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& output = SignalListener::owner<Output>(listener);
	Server& server = output.server_;
	output.wlrOutput_ = nullptr;
	server.removeOutput(output);
}

} // namespace pane
