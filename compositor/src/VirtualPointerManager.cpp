// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/VirtualPointerManager.hpp"

#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

VirtualPointerManager::VirtualPointerManager(Server& server) noexcept
	: server_{server},
	  newPointerListener_{this, &VirtualPointerManager::handleNewPointer} {}

std::unique_ptr<VirtualPointerManager> VirtualPointerManager::create(
	Server& server) {
	auto manager = std::unique_ptr<VirtualPointerManager>{
		new VirtualPointerManager{server}};
	return manager->initialize() ? std::move(manager) : nullptr;
}

bool VirtualPointerManager::initialize() {
	manager_ = wlr_virtual_pointer_manager_v1_create(server_.display());
	if (!manager_) {
		return false;
	}
	newPointerListener_.connect(manager_->events.new_virtual_pointer);
	return true;
}

VirtualPointerManager::~VirtualPointerManager() {
	newPointerListener_.disconnect();
}

const wl_global* VirtualPointerManager::global() const noexcept {
	return manager_ ? manager_->global : nullptr;
}

void VirtualPointerManager::handleNewPointer(
	wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<VirtualPointerManager>(listener);
	auto* event =
		static_cast<wlr_virtual_pointer_v1_new_pointer_event*>(data);
	self.server_.addInputDevice(&event->new_pointer->pointer.base);
}

} // namespace pane
