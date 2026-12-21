// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <list>
#include <memory>

struct wl_client;
struct wl_event_source;
struct wl_global;
struct wlr_output;
struct wlr_scene_rect;
struct wlr_scene_tree;
struct wlr_session_lock_manager_v1;
struct wlr_session_lock_surface_v1;
struct wlr_session_lock_v1;
struct wlr_surface;

namespace pane {

class Server;

// The session lock (ext-session-lock-v1, docs/design/LockScreen.md).
//
// While locked, every other scene layer is disabled, so nothing but the
// lock tree is drawn and the scene hit test (pointer, touch) can only find
// lock surfaces. Each output gets an opaque black rectangle under its lock
// surface: that is what shows before pane-lockscreen draws, and what stays
// if pane-lockscreen dies (the protocol forbids unlocking in that case).
//
// The compositor locks first (lock()), then pane-lockscreen attaches its
// ext_session_lock_v1 object. Only the pane-lockscreen process started by
// the compositor may bind the protocol, so no other client can put up a
// fake lock screen.
class SessionLock final {
public:
	static std::unique_ptr<SessionLock> create(Server& server);
	~SessionLock();

	SessionLock(const SessionLock&) = delete;
	SessionLock& operator=(const SessionLock&) = delete;

	// Blanks every output and blocks input to everything but lock
	// surfaces. Does nothing when already locked.
	void lock();
	[[nodiscard]] bool locked() const noexcept { return locked_; }
	// True once every enabled output has shown a frame with the lock
	// (the protocol's "locked" condition).
	[[nodiscard]] bool lockShown() const noexcept { return lockShown_; }
	// The lock surface that should get keyboard focus, or nullptr.
	[[nodiscard]] wlr_surface* focusSurface() const noexcept;
	// True when the surface belongs to a lock surface.
	[[nodiscard]] bool ownsSurface(wlr_surface* surface) const noexcept;
	// Called by Output after a frame was committed.
	void outputFramed(wlr_output* output);
	// Called when outputs are added, removed, moved or resized.
	void outputsChanged();
	// Called when the pane-lockscreen process exited.
	void clientGone();
	// The ext-session-lock-v1 global is visible only to the
	// pane-lockscreen client the compositor connected itself. Used by the
	// display's global filter, which must answer the same way for a client
	// all its life (libwayland wl_display_set_global_filter).
	[[nodiscard]] bool allowsGlobal(const wl_client* client,
		const wl_global* global) const noexcept;

private:
	struct OutputCover;
	struct LockSurface;

	explicit SessionLock(Server& server) noexcept;
	bool initialize();
	void setOtherLayersEnabled(bool enabled);
	void syncCovers();
	void checkAllFramed();
	void focusLockSurface();
	void finishUnlock();
	void dropLockObject();
	void removeSurface(LockSurface& surface);
	void saveFocus(wlr_surface* surface);
	void schedulePointerRefresh();
	static void handlePointerRefresh(void* data);

	static void handleSavedFocusDestroy(wl_listener* listener, void* data);
	static void handleNewLock(wl_listener* listener, void* data);
	static void handleNewSurface(wl_listener* listener, void* data);
	static void handleUnlock(wl_listener* listener, void* data);
	static void handleLockDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_session_lock_manager_v1* manager_{};
	wlr_scene_tree* tree_{};
	wlr_session_lock_v1* lockObject_{};
	bool locked_{false};
	bool lockShown_{false};
	bool lockedSent_{false};
	std::list<std::unique_ptr<OutputCover>> covers_;
	std::list<std::unique_ptr<LockSurface>> surfaces_;
	// Keyboard focus before locking, given back on unlock.
	wlr_surface* savedFocus_{};
	wl_event_source* refreshSource_{};

	SignalListener newLockListener_;
	SignalListener newSurfaceListener_;
	SignalListener unlockListener_;
	SignalListener lockDestroyListener_;
	SignalListener savedFocusListener_;
};

} // namespace pane
