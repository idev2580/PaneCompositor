// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/LauncherCapture.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {
LauncherCapture::LauncherCapture(Server& server, wlr_scene_tree& tree,
		wlr_surface& surface, pid_t pid)
	: server_{server}, tree_{tree}, surface_{surface}, pid_{pid},
	  destroyed_{this, [](wl_listener* listener, void*) {
		  auto& self = SignalListener::owner<LauncherCapture>(listener);
		  self.destroyed_.disconnect();
		  self.source_ = nullptr;
	  }} {
	wlr_ext_foreign_toplevel_handle_v1_state state{};
	state.title = "Applications";
	state.app_id = "pane-shell";
	handle_ = wlr_ext_foreign_toplevel_handle_v1_create(
		server.extForeignToplevelList(), &state);
	if (!handle_) wlr_log(WLR_ERROR, "Failed to publish Apps capture target");
}

LauncherCapture::~LauncherCapture() {
	if (handle_) wlr_ext_foreign_toplevel_handle_v1_destroy(handle_);
}

wlr_ext_image_capture_source_v1* LauncherCapture::source() {
	if (!source_) {
		source_ = wlr_ext_image_capture_source_v1_create_with_scene_node(
			&tree_.node, server_.eventLoop(), server_.allocator(), server_.renderer());
		if (source_) destroyed_.connect(source_->events.destroy);
	}
	return source_;
}
} // namespace pane
