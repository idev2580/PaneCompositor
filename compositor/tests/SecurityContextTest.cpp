// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SecurityContext.hpp"

#include <wayland-server-core.h>

#include <cstdint>
#include <cstdlib>
#include <iostream>

namespace {

void expect(bool condition, const char* message) {
	if (!condition) {
		std::cerr << "FAIL: " << message << '\n';
		std::exit(1);
	}
}

} // namespace

int main() {
	wl_display* display = wl_display_create();
	expect(display != nullptr, "wl_display_create succeeded");

	pane::SecurityContext context{display};
	expect(context.valid(), "SecurityContext created manager");

	const auto* fakeCapture =
		reinterpret_cast<const wl_global*>(static_cast<std::uintptr_t>(0x1000));
	const auto* fakePointer =
		reinterpret_cast<const wl_global*>(static_cast<std::uintptr_t>(0x2000));
	const auto* fakeNormal =
		reinterpret_cast<const wl_global*>(static_cast<std::uintptr_t>(0x3000));

	context.addPrivilegedGlobal(fakeCapture);
	context.addPrivilegedGlobal(fakePointer);

	// Unsandboxed host clients can see both privileged and normal globals.
	expect(context.allowsGlobalForSandboxed(false, fakeCapture),
		"unsandboxed client allowed privileged capture global");
	expect(context.allowsGlobalForSandboxed(false, fakePointer),
		"unsandboxed client allowed privileged virtual pointer global");
	expect(context.allowsGlobalForSandboxed(false, fakeNormal),
		"unsandboxed client allowed normal global");

	// Sandboxed clients cannot see privileged globals, only normal globals.
	expect(!context.allowsGlobalForSandboxed(true, fakeCapture),
		"sandboxed client denied privileged capture global");
	expect(!context.allowsGlobalForSandboxed(true, fakePointer),
		"sandboxed client denied privileged virtual pointer global");
	expect(context.allowsGlobalForSandboxed(true, fakeNormal),
		"sandboxed client allowed normal global");

	wl_display_destroy(display);
	return 0;
}
