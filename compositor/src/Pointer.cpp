// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/Pointer.hpp"

#include "pane/Cursor.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

Pointer::Pointer(Server& server, wlr_input_device* device) noexcept
	: server_{server}, device_{device},
	  destroyListener_{this, &Pointer::handleDestroy} {}

std::unique_ptr<Pointer> Pointer::create(Server& server,
		wlr_input_device* device) {
	auto pointer = std::unique_ptr<Pointer>{new Pointer{server, device}};
	pointer->destroyListener_.connect(device->events.destroy);
	server.cursor().attach(device);
	return pointer;
}

void Pointer::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& pointer = SignalListener::owner<Pointer>(listener);
	Server& server = pointer.server_;
	server.removePointer(pointer);
}

} // namespace pane
