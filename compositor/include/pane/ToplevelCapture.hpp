// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wl_global;
struct wlr_ext_foreign_toplevel_image_capture_source_manager_v1;

namespace pane {

class Server;

// Exposes ext_foreign_toplevel_image_capture_source_manager_v1 and fulfills
// individual window capture requests using each View's scene-graph node.
class ToplevelCapture final {
public:
	static std::unique_ptr<ToplevelCapture> create(Server& server);
	~ToplevelCapture();

	ToplevelCapture(const ToplevelCapture&) = delete;
	ToplevelCapture& operator=(const ToplevelCapture&) = delete;

	[[nodiscard]] const wl_global* global() const noexcept;

private:
	explicit ToplevelCapture(Server& server) noexcept;
	bool initialize();

	static void handleNewRequest(wl_listener* listener, void* data);

	Server& server_;
	wlr_ext_foreign_toplevel_image_capture_source_manager_v1* manager_{};
	SignalListener newRequestListener_;
};

} // namespace pane
