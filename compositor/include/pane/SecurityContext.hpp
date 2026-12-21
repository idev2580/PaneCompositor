// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <vector>

struct wl_client;
struct wl_display;
struct wl_global;
struct wlr_security_context_manager_v1;

namespace pane {

// Enforces the wp_security_context_v1 sandbox boundary (Sway/wlroots policy):
// unsandboxed host clients can bind privileged protocols (capture, virtual
// input, foreign toplevel, data control), while clients connected through a
// wp_security_context_v1 sandbox socket cannot see those globals and must
// use xdg-desktop-portal instead. The security-context manager global itself
// is also hidden from sandboxed clients to prevent nested security contexts.
class SecurityContext final {
public:
	explicit SecurityContext(wl_display* display);
	~SecurityContext() = default;

	SecurityContext(const SecurityContext&) = delete;
	SecurityContext& operator=(const SecurityContext&) = delete;

	[[nodiscard]] bool valid() const noexcept { return manager_ != nullptr; }
	void addPrivilegedGlobal(const wl_global* global);

	[[nodiscard]] bool allowsGlobal(
		const wl_client* client, const wl_global* global) const noexcept;
	[[nodiscard]] bool allowsGlobalForSandboxed(
		bool sandboxed, const wl_global* global) const noexcept;

private:
	[[nodiscard]] bool isPrivileged(const wl_global* global) const noexcept;

	wlr_security_context_manager_v1* manager_{};
	std::vector<const wl_global*> privilegedGlobals_;
};

} // namespace pane
