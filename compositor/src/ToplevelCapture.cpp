// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ToplevelCapture.hpp"

#include "pane/LauncherCapture.hpp"
#include "pane/Server.hpp"
#include "pane/View.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

ToplevelCapture::ToplevelCapture(Server& server) noexcept
	: server_{server},
	  newRequestListener_{this, &ToplevelCapture::handleNewRequest} {}

std::unique_ptr<ToplevelCapture> ToplevelCapture::create(Server& server) {
	auto capture =
		std::unique_ptr<ToplevelCapture>{new ToplevelCapture{server}};
	return capture->initialize() ? std::move(capture) : nullptr;
}

bool ToplevelCapture::initialize() {
	manager_ = wlr_ext_foreign_toplevel_image_capture_source_manager_v1_create(
		server_.display(), 1);
	if (!manager_) {
		return false;
	}
	newRequestListener_.connect(manager_->events.new_request);
	return true;
}

ToplevelCapture::~ToplevelCapture() {
	newRequestListener_.disconnect();
}

const wl_global* ToplevelCapture::global() const noexcept {
	return manager_ ? manager_->global : nullptr;
}

void ToplevelCapture::handleNewRequest(wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<ToplevelCapture>(listener);
	auto* request = static_cast<
		wlr_ext_foreign_toplevel_image_capture_source_manager_v1_request*>(
		data);
	if (!request || !request->toplevel_handle || self.server_.sessionLocked()) return;
	if (!request->toplevel_handle->data) {
		auto* launcher = self.server_.launcherCapture();
		if (launcher && launcher->handle() == request->toplevel_handle) {
			if (auto* source = launcher->source()) {
				wlr_ext_foreign_toplevel_image_capture_source_manager_v1_request_accept(
					request, source);
			}
		}
		return;
	}
	auto* view = static_cast<View*>(request->toplevel_handle->data);
	wlr_ext_image_capture_source_v1* source = view->ensureCaptureSource(
		self.server_.eventLoop(), self.server_.allocator(),
		self.server_.renderer());
	if (!source) {
		if (request->client) {
			wl_client_post_no_memory(request->client);
		}
		return;
	}
	wlr_ext_foreign_toplevel_image_capture_source_manager_v1_request_accept(
		request, source);
}

} // namespace pane
