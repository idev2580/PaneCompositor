// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_input_popup_surface_v2;
struct wlr_scene_tree;

namespace pane {

class InputMethodRelay;
class Server;

// Scene representation and cursor-relative positioning for a single
// zwp_input_popup_surface_v2 (candidate window) owned by InputMethodRelay.
class InputMethodPopup final {
public:
	static std::unique_ptr<InputMethodPopup> create(Server& server,
		InputMethodRelay& relay, wlr_input_popup_surface_v2* popup);
	~InputMethodPopup();

	InputMethodPopup(const InputMethodPopup&) = delete;
	InputMethodPopup& operator=(const InputMethodPopup&) = delete;

	void updatePosition();

private:
	InputMethodPopup(Server& server, InputMethodRelay& relay,
		wlr_input_popup_surface_v2* popup) noexcept;
	bool initialize();

	static void handleMap(wl_listener* listener, void* data);
	static void handleUnmap(wl_listener* listener, void* data);
	static void handleCommit(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	InputMethodRelay& relay_;
	wlr_input_popup_surface_v2* popup_{};
	wlr_scene_tree* sceneTree_{};
	SignalListener mapListener_;
	SignalListener unmapListener_;
	SignalListener commitListener_;
	SignalListener destroyListener_;
};

} // namespace pane
