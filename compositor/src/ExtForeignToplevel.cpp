// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ExtForeignToplevel.hpp"

#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

ExtForeignToplevel::ExtForeignToplevel(Server& server, View& view) noexcept
	: server_{server},
	  view_{view},
	  titleListener_{this, &ExtForeignToplevel::handleMetadata},
	  appIdListener_{this, &ExtForeignToplevel::handleMetadata} {}

std::unique_ptr<ExtForeignToplevel> ExtForeignToplevel::create(Server& server,
	View& view, wlr_ext_foreign_toplevel_list_v1* list) {
	if (!list) {
		return nullptr;
	}
	auto item =
		std::unique_ptr<ExtForeignToplevel>{new ExtForeignToplevel{server, view}};
	wlr_ext_foreign_toplevel_handle_v1_state state{};
	state.title = view.title();
	state.app_id = view.appId();
	item->handle_ = wlr_ext_foreign_toplevel_handle_v1_create(list, &state);
	if (!item->handle_) {
		return nullptr;
	}
	item->handle_->data = &view;
	item->titleListener_.connect(view.titleChanged());
	item->appIdListener_.connect(view.appIdChanged());
	return item;
}

ExtForeignToplevel::~ExtForeignToplevel() {
	titleListener_.disconnect();
	appIdListener_.disconnect();
	if (handle_) {
		handle_->data = nullptr;
		wlr_ext_foreign_toplevel_handle_v1_destroy(handle_);
		handle_ = nullptr;
	}
}

void ExtForeignToplevel::update() {
	if (!handle_) {
		return;
	}
	wlr_ext_foreign_toplevel_handle_v1_state state{};
	state.title = view_.title();
	state.app_id = view_.appId();
	wlr_ext_foreign_toplevel_handle_v1_update_state(handle_, &state);
}

std::string ExtForeignToplevel::identifier() const {
	return (handle_ && handle_->identifier) ? std::string{handle_->identifier}
											: std::string{};
}

void ExtForeignToplevel::handleMetadata(wl_listener* listener, void*) {
	auto& self = SignalListener::owner<ExtForeignToplevel>(listener);
	self.update();
	self.server_.emitWindowsChanged();
}

} // namespace pane
