// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wl_global;
struct wlr_virtual_pointer_manager_v1;

namespace pane {

class Server;

// Exposes zwlr_virtual_pointer_manager_v1 for unsandboxed clients (restricted
// from sandboxed clients by SecurityContext) and attaches newly created
// virtual pointers to the compositor's seat/cursor pipeline.
class VirtualPointerManager final {
public:
	static std::unique_ptr<VirtualPointerManager> create(Server& server);
	~VirtualPointerManager();

	VirtualPointerManager(const VirtualPointerManager&) = delete;
	VirtualPointerManager& operator=(const VirtualPointerManager&) = delete;

	[[nodiscard]] const wl_global* global() const noexcept;

private:
	explicit VirtualPointerManager(Server& server) noexcept;
	bool initialize();

	static void handleNewPointer(wl_listener* listener, void* data);

	Server& server_;
	wlr_virtual_pointer_manager_v1* manager_{};
	SignalListener newPointerListener_;
};

} // namespace pane
