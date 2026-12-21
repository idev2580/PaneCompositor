// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/Wlroots.hpp"

#include <chrono>
#include <memory>
#include <vector>

namespace pane {

class Server;
class View;

// Wait for restored client content, then scale that content down to its final size.
class WindowRestoreAnimation final {
public:
	static std::unique_ptr<WindowRestoreAnimation> create(Server& server,
		View& view, const wlr_box& from, const wlr_box& target);
	~WindowRestoreAnimation();
	WindowRestoreAnimation(const WindowRestoreAnimation&) = delete;
	WindowRestoreAnimation& operator=(const WindowRestoreAnimation&) = delete;

	void moveTarget(int x, int y);
	void useRestoredContent();
	void hide();
	[[nodiscard]] bool active() const noexcept { return active_; }
	[[nodiscard]] bool finished() const noexcept { return finished_; }

private:
	WindowRestoreAnimation(View& view, const wlr_box& from, const wlr_box& target);
	bool initialize(Server& server);
	void render(double progress);
	static void captureBuffer(wlr_scene_buffer* buffer, int x, int y, void* data);
	static int handleTimer(void* data);

	struct Buffer {
		wlr_scene_buffer* node{};
		wlr_box geometry{};
	};
	View& view_;
	wlr_scene_tree* tree_{};
	wl_event_source* timer_{};
	std::vector<Buffer> buffers_;
	wlr_box from_{};
	wlr_box target_{};
	wlr_box contentGeometry_{};
	std::chrono::steady_clock::time_point started_{};
	double progress_{};
	bool active_{};
	bool finished_{};
	bool captureFailed_{};
	bool contentReady_{};
};

} // namespace pane
