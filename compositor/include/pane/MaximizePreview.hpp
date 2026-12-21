// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/Wlroots.hpp"

#include <array>
#include <memory>
#include <chrono>

namespace pane {

class Server;

class MaximizePreview final {
public:
	static std::unique_ptr<MaximizePreview> create(Server& server);
	~MaximizePreview();
	MaximizePreview(const MaximizePreview&) = delete;
	MaximizePreview& operator=(const MaximizePreview&) = delete;

	void show(const wlr_box& from, const wlr_box& target);
	void hide() noexcept;
	[[nodiscard]] bool visible() const noexcept { return visible_; }

private:
	explicit MaximizePreview(Server& server) noexcept;
	bool initialize();
	void render(double progress);
	static int handleTimer(void* data);

	Server& server_;
	wlr_scene_tree* tree_{};
	wlr_scene_rect* fill_{};
	std::array<wlr_scene_rect*, 4> borders_{};
	wl_event_source* timer_{};
	wlr_box from_{};
	wlr_box target_{};
	std::chrono::steady_clock::time_point started_{};
	bool visible_{};
};

} // namespace pane
