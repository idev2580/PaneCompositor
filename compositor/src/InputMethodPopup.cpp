// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/InputMethodPopup.hpp"

#include "pane/InputMethodRelay.hpp"
#include "pane/SceneSurfaceOrigin.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>
#include <cmath>

namespace pane {

InputMethodPopup::InputMethodPopup(Server& server, InputMethodRelay& relay,
		wlr_input_popup_surface_v2* popup) noexcept
	: server_{server}, relay_{relay}, popup_{popup},
	  mapListener_{this, &InputMethodPopup::handleMap},
	  unmapListener_{this, &InputMethodPopup::handleUnmap},
	  commitListener_{this, &InputMethodPopup::handleCommit},
	  destroyListener_{this, &InputMethodPopup::handleDestroy} {}

std::unique_ptr<InputMethodPopup> InputMethodPopup::create(Server& server,
		InputMethodRelay& relay, wlr_input_popup_surface_v2* popup) {
	auto item = std::unique_ptr<InputMethodPopup>{
		new InputMethodPopup{server, relay, popup}};
	return item->initialize() ? std::move(item) : nullptr;
}

bool InputMethodPopup::initialize() {
	sceneTree_ = wlr_scene_subsurface_tree_create(
		server_.layerTree(ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY), popup_->surface);
	if (!sceneTree_) {
		return false;
	}
	wlr_scene_node_set_enabled(&sceneTree_->node, false);
	mapListener_.connect(popup_->surface->events.map);
	unmapListener_.connect(popup_->surface->events.unmap);
	commitListener_.connect(popup_->surface->events.commit);
	destroyListener_.connect(popup_->events.destroy);
	if (popup_->surface->mapped) {
		updatePosition();
	}
	return true;
}

InputMethodPopup::~InputMethodPopup() {
	mapListener_.disconnect();
	unmapListener_.disconnect();
	commitListener_.disconnect();
	destroyListener_.disconnect();
	if (sceneTree_) {
		wlr_scene_node_destroy(&sceneTree_->node);
		sceneTree_ = nullptr;
	}
}

void InputMethodPopup::updatePosition() {
	if (!sceneTree_ || !popup_) {
		return;
	}
	wlr_text_input_v3* textInput = relay_.activeTextInput();
	if (!textInput || !textInput->focused_surface || !popup_->surface->mapped) {
		wlr_scene_node_set_enabled(&sceneTree_->node, false);
		return;
	}

	double originX = 0.0;
	double originY = 0.0;
	if (!sceneSurfaceOrigin(server_.scene()->tree.node,
			textInput->focused_surface, originX, originY)) {
		wlr_scene_node_set_enabled(&sceneTree_->node, false);
		return;
	}

	wlr_box cursor{};
	if ((textInput->current.features &
			WLR_TEXT_INPUT_V3_FEATURE_CURSOR_RECTANGLE) != 0U) {
		cursor = textInput->current.cursor_rectangle;
	}
	cursor.x += static_cast<int>(std::lround(originX));
	cursor.y += static_cast<int>(std::lround(originY));

	wlr_output* output = wlr_output_layout_output_at(
		server_.outputLayout(), cursor.x, cursor.y);
	if (!output) {
		output = wlr_output_layout_get_center_output(server_.outputLayout());
	}

	const int popupWidth = popup_->surface->current.width;
	const int popupHeight = popup_->surface->current.height;
	int popupX = cursor.x;
	int popupY = cursor.y + cursor.height;

	if (output) {
		wlr_box outBox{};
		wlr_output_layout_get_box(server_.outputLayout(), output, &outBox);
		if (popupY + popupHeight > outBox.y + outBox.height &&
				cursor.y - popupHeight >= outBox.y) {
			popupY = cursor.y - popupHeight;
		}
		const int maxX = std::max(outBox.x, outBox.x + outBox.width - popupWidth);
		const int maxY = std::max(outBox.y, outBox.y + outBox.height - popupHeight);
		popupX = std::clamp(popupX, outBox.x, maxX);
		popupY = std::clamp(popupY, outBox.y, maxY);
	}

	wlr_scene_node_set_position(&sceneTree_->node, popupX, popupY);
	wlr_scene_node_set_enabled(&sceneTree_->node, true);

	wlr_box relativeCursor{
		cursor.x - popupX,
		cursor.y - popupY,
		cursor.width,
		cursor.height,
	};
	wlr_input_popup_surface_v2_send_text_input_rectangle(
		popup_, &relativeCursor);
}

void InputMethodPopup::handleMap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<InputMethodPopup>(listener).updatePosition();
}

void InputMethodPopup::handleUnmap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<InputMethodPopup>(listener);
	if (self.sceneTree_) {
		wlr_scene_node_set_enabled(&self.sceneTree_->node, false);
	}
}

void InputMethodPopup::handleCommit(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<InputMethodPopup>(listener).updatePosition();
}

void InputMethodPopup::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<InputMethodPopup>(listener);
	self.popup_ = nullptr;
	self.relay_.removePopup(self);
}

} // namespace pane
