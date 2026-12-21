// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SecurityContext.hpp"

#include "pane/Wlroots.hpp"

#include <algorithm>

namespace pane {

SecurityContext::SecurityContext(wl_display* display) {
	if (!display) {
		return;
	}
	manager_ = wlr_security_context_manager_v1_create(display);
	if (manager_ && manager_->global) {
		// Prevent sandboxed clients from creating nested security contexts.
		addPrivilegedGlobal(manager_->global);
	}
}

void SecurityContext::addPrivilegedGlobal(const wl_global* global) {
	if (!global) {
		return;
	}
	if (!isPrivileged(global)) {
		privilegedGlobals_.push_back(global);
	}
}

bool SecurityContext::isPrivileged(const wl_global* global) const noexcept {
	return std::find(privilegedGlobals_.begin(), privilegedGlobals_.end(),
			   global) != privilegedGlobals_.end();
}

bool SecurityContext::allowsGlobalForSandboxed(
	bool sandboxed, const wl_global* global) const noexcept {
	if (!global || !isPrivileged(global)) {
		return true;
	}
	return !sandboxed;
}

bool SecurityContext::allowsGlobal(
	const wl_client* client, const wl_global* global) const noexcept {
	if (!global || !isPrivileged(global)) {
		return true;
	}
	if (!manager_ || !client) {
		return true;
	}
	const wlr_security_context_v1_state* state =
		wlr_security_context_manager_v1_lookup_client(manager_, client);
	return allowsGlobalForSandboxed(state != nullptr, global);
}

} // namespace pane
