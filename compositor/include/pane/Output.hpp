// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/DisplayConfig.hpp"
#include "pane/SignalListener.hpp"

#include <memory>
#include <string>

struct wlr_output;
struct wlr_output_mode;
struct wlr_output_state;
struct wlr_scene_output;

namespace pane {

class Server;

class Output final {
public:
	// `startOff`: the screens are off, so the new output starts dark.
	static std::unique_ptr<Output> create(Server& server,
		wlr_output* wlrOutput, bool startOff, const DisplayConfig& restore);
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

	// Turns the screen off (disables the wlroots output) or back on for
	// PowerManager, separately from the display settings' `enabled`.
	// While off, apply() keeps mode/scale/transform/enabled changes and
	// commits them when the screen comes back on; info() keeps reporting
	// the configured state so settings clients do not see a disabled
	// monitor. Returns false when the commit failed.
	bool setScreenOff(bool off);
	[[nodiscard]] bool screenOff() const noexcept { return screenOff_; }

private:
	Output(Server& server, wlr_output* wlrOutput) noexcept;
	bool initialize(bool startOff, const DisplayConfig& restore);
	// The state that turns the screen back on (or keeps it disabled when
	// configured so). Returns whether it enables the output.
	bool fillWakeState(wlr_output_state& state) const;
	[[nodiscard]] DisplayInfo reportedInfo() const;
	void fillState(wlr_output_state& state, const DisplayConfig& config) const;
	void mergePending(const DisplayConfig& config);

	static void detachScene(wl_listener* listener, void* data);
	static int retryFrame(void* data);
	static void handleFrame(wl_listener* listener, void* data);
	static void handleRequestState(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_output* wlrOutput_{};
	wlr_scene_output* sceneOutput_{};
	wl_event_source* retryTimer_{};
	int retryDelayMs_{};
	bool retryPending_{};
	bool screenOff_{};
	// State saved when the screen was turned off.
	bool configuredEnabled_{};
	wlr_output_mode* savedMode_{};
	int savedWidth_{};
	int savedHeight_{};
	int savedRefresh_{};
	// Display settings applied while the screen was off.
	DisplayConfig pending_{};
	SignalListener detachSceneListener_;
	SignalListener frameListener_;
	SignalListener requestStateListener_;
	SignalListener destroyListener_;
};

} // namespace pane
