// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

struct pw_context;
struct pw_core;
struct pw_thread_loop;

namespace pane::portal {

// Owns the libpipewire thread loop, context, and core connection shared by
// ScreenCast streams, and hands out fresh PipeWire client fds for
// org.freedesktop.impl.portal.ScreenCast.OpenPipeWireRemote.
class PipeWireContext final {
public:
	PipeWireContext();
	~PipeWireContext();

	PipeWireContext(const PipeWireContext&) = delete;
	PipeWireContext& operator=(const PipeWireContext&) = delete;

	bool initialize();
	[[nodiscard]] bool available() const noexcept { return core_ != nullptr; }

	[[nodiscard]] pw_thread_loop* threadLoop() const noexcept { return loop_; }
	[[nodiscard]] pw_core* core() const noexcept { return core_; }

	// Returns an owned PipeWire socket fd (>= 0) or -1 on failure.
	[[nodiscard]] int openRemoteFd();

private:
	pw_thread_loop* loop_{};
	pw_context* context_{};
	pw_core* core_{};
	bool initialized_{};
};

} // namespace pane::portal
