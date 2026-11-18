#pragma once

#include "pane/DisplayConfig.hpp"
#include "pane/SignalListener.hpp"

#include <memory>
#include <string>

struct wlr_output;
struct wlr_scene_output;

namespace pane {

class Server;

class Output final {
public:
	static std::unique_ptr<Output> create(Server& server,
		wlr_output* wlrOutput);
	~Output();

	Output(const Output&) = delete;
	Output& operator=(const Output&) = delete;

	[[nodiscard]] const char* name() const noexcept;
	[[nodiscard]] wlr_output* wlrOutput() const noexcept {
		return wlrOutput_;
	}
	[[nodiscard]] DisplayModeList modes() const;
	[[nodiscard]] DisplayInfo info(bool primary) const;
	bool apply(const DisplayConfig& config);

private:
	Output(Server& server, wlr_output* wlrOutput) noexcept;
	bool initialize();

	static void handleFrame(wl_listener* listener, void* data);
	static void handleRequestState(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_output* wlrOutput_{};
	wlr_scene_output* sceneOutput_{};
	SignalListener frameListener_;
	SignalListener requestStateListener_;
	SignalListener destroyListener_;
};

} // namespace pane
