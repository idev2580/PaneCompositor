// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"
#include <sys/types.h>

struct wlr_ext_foreign_toplevel_handle_v1;
struct wlr_ext_image_capture_source_v1;
struct wlr_scene_tree;
struct wlr_surface;

namespace pane {
class Server;

// A capture target for one mapping of the shell's Applications panel.
class LauncherCapture final {
public:
	LauncherCapture(Server& server, wlr_scene_tree& tree, wlr_surface& surface, pid_t pid);
	~LauncherCapture();
	LauncherCapture(const LauncherCapture&) = delete;
	LauncherCapture& operator=(const LauncherCapture&) = delete;

	wlr_ext_image_capture_source_v1* source();
	wlr_ext_foreign_toplevel_handle_v1* handle() const { return handle_; }
	wlr_scene_tree& tree() const { return tree_; }
	wlr_surface& surface() const { return surface_; }
	pid_t pid() const { return pid_; }

private:
	Server& server_;
	wlr_scene_tree& tree_;
	wlr_surface& surface_;
	pid_t pid_;
	wlr_ext_foreign_toplevel_handle_v1* handle_{};
	wlr_ext_image_capture_source_v1* source_{};
	SignalListener destroyed_;
};
} // namespace pane
