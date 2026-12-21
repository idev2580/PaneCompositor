// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <memory>

struct wlr_input_device;

namespace pane {

class Server;

class Pointer final {
public:
	static std::unique_ptr<Pointer> create(Server& server,
		wlr_input_device* device);
	~Pointer() = default;

	Pointer(const Pointer&) = delete;
	Pointer& operator=(const Pointer&) = delete;

	[[nodiscard]] wlr_input_device* device() const noexcept {
		return device_;
	}

private:
	Pointer(Server& server, wlr_input_device* device) noexcept;
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_input_device* device_{};
	SignalListener destroyListener_;
};

} // namespace pane

