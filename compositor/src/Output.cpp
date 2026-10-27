#include "pane/Output.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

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
	wlr_box fullArea{};
	wlr_output_layout_get_box(server_.outputLayout(), wlrOutput_, &fullArea);
	usableArea_ = fullArea;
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
