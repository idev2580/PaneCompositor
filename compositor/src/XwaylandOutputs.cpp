// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/XwaylandOutputs.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

extern "C" {
#include "xdg-output-unstable-v1-protocol.h"
}

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace pane {
namespace {

constexpr std::uint32_t managerVersion = 3;

int toX(int layout, double scale) {
	return static_cast<int>(std::lround(layout * scale));
}

} // namespace

struct XwaylandOutputs::Item {
	XwaylandOutputs* owner{};
	wl_resource* xdgOutput{};
	wl_resource* wlOutput{};
	wl_listener wlOutputDestroy{};
	// What was sent last, to skip resending unchanged geometry (Xwayland
	// re-runs its RandR update for every wl_output.done).
	wlr_box sent{};
	bool hasSent{};
	bool namesSent{};
};

XwaylandOutputs::XwaylandOutputs(Server& server, double scale) noexcept
	: server_{server}, scale_{scale} {}

std::unique_ptr<XwaylandOutputs> XwaylandOutputs::create(Server& server,
		double scale) {
	auto self = std::unique_ptr<XwaylandOutputs>{
		new XwaylandOutputs{server, scale}};
	self->global_ = wl_global_create(server.display(),
		&zxdg_output_manager_v1_interface, managerVersion, self.get(),
		&XwaylandOutputs::bind);
	return self->global_ ? std::move(self) : nullptr;
}

XwaylandOutputs::~XwaylandOutputs() {
	// Resources outlive the global until their clients go away; make their
	// destructors forget this object.
	for (const auto& item : items_) {
		wl_resource_set_user_data(item->xdgOutput, nullptr);
		if (item->wlOutput) wl_list_remove(&item->wlOutputDestroy.link);
	}
	items_.clear();
	for (wl_resource* manager : managers_) {
		wl_resource_set_user_data(manager, nullptr);
	}
	managers_.clear();
	if (global_) wl_global_destroy(global_);
}

void XwaylandOutputs::setScale(double scale) {
	if (scale <= 0.0 || scale == scale_) return;
	scale_ = scale;
	update();
}

void XwaylandOutputs::update() {
	for (const auto& item : items_) send(*item, false);
}

void XwaylandOutputs::send(Item& item, bool initial) {
	if (!item.wlOutput) return;
	wlr_output* output = wlr_output_from_resource(item.wlOutput);
	if (!output) return;
	wlr_box box{};
	wlr_output_layout_get_box(server_.outputLayout(), output, &box);
	if (wlr_box_empty(&box)) return;
	// Convert both edges so neighbouring outputs stay edge to edge.
	const int x = toX(box.x, scale_);
	const int y = toX(box.y, scale_);
	const int width = std::max(1, toX(box.x + box.width, scale_) - x);
	const int height = std::max(1, toX(box.y + box.height, scale_) - y);
	const wlr_box geometry{x, y, width, height};
	if (!initial && item.hasSent && wlr_box_equal(&geometry, &item.sent)) {
		return;
	}
	item.sent = geometry;
	item.hasSent = true;
	zxdg_output_v1_send_logical_position(item.xdgOutput, x, y);
	zxdg_output_v1_send_logical_size(item.xdgOutput, width, height);
	const int version = wl_resource_get_version(item.xdgOutput);
	// Sent with the first geometry, which can come after the initial
	// request when the output was not in the layout yet.
	if (!item.namesSent && version >= ZXDG_OUTPUT_V1_NAME_SINCE_VERSION) {
		item.namesSent = true;
		zxdg_output_v1_send_name(item.xdgOutput, output->name);
		if (output->description) {
			zxdg_output_v1_send_description(item.xdgOutput,
				output->description);
		}
	}
	// Version 3 deprecates xdg_output.done: the atomic update ends with
	// wl_output.done instead (xdg-output-unstable-v1.xml).
	if (version >= 3) {
		if (wl_resource_get_version(item.wlOutput) >=
				WL_OUTPUT_DONE_SINCE_VERSION) {
			wl_output_send_done(item.wlOutput);
		}
	} else {
		zxdg_output_v1_send_done(item.xdgOutput);
	}
}

void XwaylandOutputs::remove(Item& item) {
	if (item.wlOutput) wl_list_remove(&item.wlOutputDestroy.link);
	const auto it = std::find_if(items_.begin(), items_.end(),
		[&item](const auto& entry) { return entry.get() == &item; });
	if (it != items_.end()) items_.erase(it);
}

void XwaylandOutputs::bind(wl_client* client, void* data,
		std::uint32_t version, std::uint32_t id) {
	static const struct zxdg_output_manager_v1_interface impl = {
		.destroy = &XwaylandOutputs::handleManagerDestroy,
		.get_xdg_output = &XwaylandOutputs::handleGetXdgOutput,
	};
	wl_resource* resource = wl_resource_create(client,
		&zxdg_output_manager_v1_interface,
		static_cast<int>(std::min(version, managerVersion)), id);
	if (!resource) {
		wl_client_post_no_memory(client);
		return;
	}
	wl_resource_set_implementation(resource, &impl, data,
		&XwaylandOutputs::handleManagerResourceDestroy);
	static_cast<XwaylandOutputs*>(data)->managers_.push_back(resource);
}

void XwaylandOutputs::handleManagerResourceDestroy(wl_resource* resource) {
	auto* self =
		static_cast<XwaylandOutputs*>(wl_resource_get_user_data(resource));
	if (self) self->managers_.remove(resource);
}

void XwaylandOutputs::handleManagerDestroy(wl_client* client,
		wl_resource* resource) {
	static_cast<void>(client);
	wl_resource_destroy(resource);
}

void XwaylandOutputs::handleGetXdgOutput(wl_client* client,
		wl_resource* resource, std::uint32_t id, wl_resource* outputResource) {
	static const struct zxdg_output_v1_interface impl = {
		.destroy = &XwaylandOutputs::handleOutputDestroy,
	};
	auto* self = static_cast<XwaylandOutputs*>(wl_resource_get_user_data(resource));
	wl_resource* xdgOutput = wl_resource_create(client,
		&zxdg_output_v1_interface, wl_resource_get_version(resource), id);
	if (!xdgOutput) {
		wl_client_post_no_memory(client);
		return;
	}
	if (!self) {
		// The global is gone: an inert object.
		wl_resource_set_implementation(xdgOutput, &impl, nullptr, nullptr);
		return;
	}
	auto item = std::make_unique<Item>();
	item->owner = self;
	item->xdgOutput = xdgOutput;
	item->wlOutput = outputResource;
	item->wlOutputDestroy.notify = &XwaylandOutputs::handleWlOutputDestroy;
	wl_resource_add_destroy_listener(outputResource, &item->wlOutputDestroy);
	wl_resource_set_implementation(xdgOutput, &impl, item.get(),
		&XwaylandOutputs::handleOutputResourceDestroy);
	Item& stored = *item;
	self->items_.push_back(std::move(item));
	self->send(stored, true);
}

void XwaylandOutputs::handleOutputDestroy(wl_client* client,
		wl_resource* resource) {
	static_cast<void>(client);
	wl_resource_destroy(resource);
}

void XwaylandOutputs::handleOutputResourceDestroy(wl_resource* resource) {
	auto* item = static_cast<Item*>(wl_resource_get_user_data(resource));
	if (item && item->owner) item->owner->remove(*item);
}

void XwaylandOutputs::handleWlOutputDestroy(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto* item = reinterpret_cast<Item*>(reinterpret_cast<char*>(listener) -
		offsetof(Item, wlOutputDestroy));
	wl_list_remove(&item->wlOutputDestroy.link);
	wl_list_init(&item->wlOutputDestroy.link);
	item->wlOutput = nullptr;
}

} // namespace pane
