// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_xdg_popup;
struct wlr_scene_tree;

namespace pane {

class Server;

class Popup final {
public:
	static std::unique_ptr<Popup> create(Server& server, wlr_xdg_popup* popup);
	~Popup();
	Popup(const Popup&) = delete;
	Popup& operator=(const Popup&) = delete;

private:
	Popup(Server& server, wlr_xdg_popup* popup) noexcept;
	bool createScene();
	void configure();
	static void handleCommit(wl_listener* listener, void* data);
	static void handleReposition(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_xdg_popup* popup_{};
	wlr_scene_tree* sceneTree_{};
	SignalListener commitListener_;
	SignalListener repositionListener_;
	SignalListener destroyListener_;
};

} // namespace pane
