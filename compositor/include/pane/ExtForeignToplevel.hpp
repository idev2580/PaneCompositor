// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>
#include <string>

struct wlr_ext_foreign_toplevel_handle_v1;
struct wlr_ext_foreign_toplevel_list_v1;

namespace pane {

class Server;
class View;

// Per-view handle for the standardized ext-foreign-toplevel-list-v1 protocol.
// Keeps title and app_id synchronized and binds handle->data back to the
// owning View so ToplevelCapture can resolve capture requests.
class ExtForeignToplevel final {
public:
	static std::unique_ptr<ExtForeignToplevel> create(Server& server,
		View& view, wlr_ext_foreign_toplevel_list_v1* list);
	~ExtForeignToplevel();

	ExtForeignToplevel(const ExtForeignToplevel&) = delete;
	ExtForeignToplevel& operator=(const ExtForeignToplevel&) = delete;

	void update();
	[[nodiscard]] std::string identifier() const;
	[[nodiscard]] wlr_ext_foreign_toplevel_handle_v1* handle() const noexcept {
		return handle_;
	}

private:
	ExtForeignToplevel(Server& server, View& view) noexcept;

	static void handleMetadata(wl_listener* listener, void* data);

	Server& server_;
	View& view_;
	wlr_ext_foreign_toplevel_handle_v1* handle_{};
	SignalListener titleListener_;
	SignalListener appIdListener_;
};

} // namespace pane
