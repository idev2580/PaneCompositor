// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SessionLock.hpp"

#include "pane/Cursor.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>

namespace pane {

// Opaque black under each lock surface (and alone while pane-lockscreen
// has not drawn yet, or after it died).
struct SessionLock::OutputCover {
	wlr_output* output{};
	wlr_scene_rect* rect{};
	// A frame with the lock was committed; the next frame event means the
	// page flip of that commit is done and the lock is really on screen.
	bool committed{false};
	bool framed{false};
};

struct SessionLock::LockSurface {
	LockSurface(SessionLock& owner, wlr_session_lock_surface_v1* surface)
		: lock{owner}, lockSurface{surface},
		  mapListener{this, &LockSurface::handleMap},
		  destroyListener{this, &LockSurface::handleDestroy} {}
	~LockSurface() {
		mapListener.disconnect();
		destroyListener.disconnect();
		if (tree) {
			wlr_scene_node_destroy(&tree->node);
			tree = nullptr;
		}
	}

	void place(const wlr_box& box) {
		if (tree) {
			wlr_scene_node_set_position(&tree->node, box.x, box.y);
		}
		// Configure only on a real size change: every configure makes the
		// client ack and redraw.
		if (box.width > 0 && box.height > 0 &&
				(box.width != width || box.height != height)) {
			width = box.width;
			height = box.height;
			wlr_session_lock_surface_v1_configure(lockSurface,
				static_cast<std::uint32_t>(box.width),
				static_cast<std::uint32_t>(box.height));
		}
	}

	static void handleMap(wl_listener* listener, void* data) {
		static_cast<void>(data);
		auto& self = SignalListener::owner<LockSurface>(listener);
		if (!self.lock.server_.seat()->keyboard_state.focused_surface ||
				!self.lock.ownsSurface(
					self.lock.server_.seat()->keyboard_state.focused_surface)) {
			self.lock.focusLockSurface();
		}
		self.lock.server_.lockscreenWorking();
		// Pointer enter, so a click works without moving first. Deferred:
		// the scene node gets the surface's buffer only after this map
		// signal, so a hit test now would miss the new surface.
		self.lock.schedulePointerRefresh();
	}

	static void handleDestroy(wl_listener* listener, void* data) {
		static_cast<void>(data);
		auto& self = SignalListener::owner<LockSurface>(listener);
		self.lock.removeSurface(self);
	}

	SessionLock& lock;
	wlr_session_lock_surface_v1* lockSurface{};
	// Our own container around the client's surface tree, so destroying
	// the lock surface role removes what was drawn even if the client
	// keeps its wl_surface.
	wlr_scene_tree* tree{};
	int width{0};
	int height{0};
	SignalListener mapListener;
	SignalListener destroyListener;
};

SessionLock::SessionLock(Server& server) noexcept
	: server_{server},
	  newLockListener_{this, &SessionLock::handleNewLock},
	  newSurfaceListener_{this, &SessionLock::handleNewSurface},
	  unlockListener_{this, &SessionLock::handleUnlock},
	  lockDestroyListener_{this, &SessionLock::handleLockDestroy},
	  savedFocusListener_{this, &SessionLock::handleSavedFocusDestroy} {}

std::unique_ptr<SessionLock> SessionLock::create(Server& server) {
	auto lock = std::unique_ptr<SessionLock>{new SessionLock{server}};
	return lock->initialize() ? std::move(lock) : nullptr;
}

bool SessionLock::initialize() {
	manager_ = wlr_session_lock_manager_v1_create(server_.display());
	// Above every layer-shell layer; disabled while unlocked.
	tree_ = wlr_scene_tree_create(&server_.scene()->tree);
	if (!manager_ || !tree_) {
		return false;
	}
	wlr_scene_node_set_enabled(&tree_->node, false);
	newLockListener_.connect(manager_->events.new_lock);
	return true;
}

void SessionLock::schedulePointerRefresh() {
	if (refreshSource_) {
		return;
	}
	refreshSource_ = wl_event_loop_add_idle(server_.eventLoop(),
		&SessionLock::handlePointerRefresh, this);
}

void SessionLock::handlePointerRefresh(void* data) {
	auto& self = *static_cast<SessionLock*>(data);
	// An idle source removes itself after running.
	self.refreshSource_ = nullptr;
	if (self.locked_) {
		self.server_.cursor().refreshFocus();
	}
}

SessionLock::~SessionLock() {
	if (refreshSource_) {
		wl_event_source_remove(refreshSource_);
		refreshSource_ = nullptr;
	}
	newLockListener_.disconnect();
	saveFocus(nullptr);
	dropLockObject();
	surfaces_.clear();
	covers_.clear();
}

bool SessionLock::allowsGlobal(const wl_client* client,
	const wl_global* global) const noexcept {
	if (!manager_ || global != manager_->global) {
		return true;
	}
	return client != nullptr && client == server_.lockscreenClient();
}

void SessionLock::lock() {
	if (locked_) {
		return;
	}
	wlr_log(WLR_INFO, "Locking the session");
	locked_ = true;
	lockShown_ = false;
	lockedSent_ = false;
	server_.cursor().cancelInteractive();
	server_.cancelAllTouches();
	wlr_seat_pointer_notify_clear_focus(server_.seat());
	// A client cursor surface is drawn outside the scene; drop it.
	server_.cursor().resetImage();
	saveFocus(server_.seat()->keyboard_state.focused_surface);
	wlr_seat_keyboard_notify_clear_focus(server_.seat());
	setOtherLayersEnabled(false);
	wlr_scene_node_raise_to_top(&tree_->node);
	wlr_scene_node_set_enabled(&tree_->node, true);
	syncCovers();
	server_.scheduleFrames();
	server_.emitLockedChanged();
	// With no output switched on there is nothing to wait for.
	checkAllFramed();
}

wlr_surface* SessionLock::focusSurface() const noexcept {
	if (!locked_) {
		return nullptr;
	}
	wlr_surface* focused = server_.seat()->keyboard_state.focused_surface;
	if (focused && ownsSurface(focused)) {
		return wlr_surface_get_root_surface(focused);
	}
	const wlr_output* pointed = wlr_output_layout_output_at(
		server_.outputLayout(), server_.cursor().handle()->x,
		server_.cursor().handle()->y);
	wlr_surface* fallback = nullptr;
	for (const auto& item : surfaces_) {
		wlr_surface* surface = item->lockSurface->surface;
		if (!surface || !surface->mapped) {
			continue;
		}
		if (item->lockSurface->output == pointed) {
			return surface;
		}
		if (!fallback) {
			fallback = surface;
		}
	}
	return fallback;
}

bool SessionLock::ownsSurface(wlr_surface* surface) const noexcept {
	if (!surface) {
		return false;
	}
	wlr_surface* root = wlr_surface_get_root_surface(surface);
	return std::any_of(surfaces_.begin(), surfaces_.end(),
		[root](const auto& item) {
			return item->lockSurface->surface == root;
		});
}

void SessionLock::outputFramed(wlr_output* output) {
	if (!locked_ || lockShown_) {
		return;
	}
	for (const auto& cover : covers_) {
		if (cover->output != output) {
			continue;
		}
		if (cover->committed) {
			cover->framed = true;
		} else {
			cover->committed = true;
			// Make sure a next frame event comes to confirm the flip.
			wlr_output_schedule_frame(output);
		}
	}
	checkAllFramed();
}

void SessionLock::outputsChanged() {
	if (locked_) {
		syncCovers();
		checkAllFramed();
	}
}

void SessionLock::syncCovers() {
	// Drop covers of outputs that left the layout.
	covers_.remove_if([this](const auto& cover) {
		wlr_box box{};
		wlr_output_layout_get_box(server_.outputLayout(), cover->output, &box);
		if (wlr_box_empty(&box)) {
			wlr_scene_node_destroy(&cover->rect->node);
			return true;
		}
		return false;
	});
	static constexpr float black[4]{0.0F, 0.0F, 0.0F, 1.0F};
	for (wlr_output* output : server_.layoutOutputs()) {
		wlr_box box{};
		wlr_output_layout_get_box(server_.outputLayout(), output, &box);
		auto iterator = std::find_if(covers_.begin(), covers_.end(),
			[output](const auto& cover) { return cover->output == output; });
		if (iterator == covers_.end()) {
			auto cover = std::make_unique<OutputCover>();
			cover->output = output;
			cover->rect = wlr_scene_rect_create(tree_, box.width, box.height,
				black);
			if (!cover->rect) {
				continue;
			}
			// Covers stay below the lock surfaces.
			wlr_scene_node_lower_to_bottom(&cover->rect->node);
			iterator = covers_.insert(covers_.end(), std::move(cover));
		}
		wlr_scene_rect_set_size((*iterator)->rect, box.width, box.height);
		wlr_scene_node_set_position(&(*iterator)->rect->node, box.x, box.y);
	}
	for (const auto& item : surfaces_) {
		wlr_box box{};
		wlr_output_layout_get_box(server_.outputLayout(),
			item->lockSurface->output, &box);
		item->place(box);
	}
}

void SessionLock::checkAllFramed() {
	if (!locked_ || lockShown_) {
		return;
	}
	for (const auto& cover : covers_) {
		// A disabled (switched off) output shows nothing at all.
		if (cover->output->enabled && !cover->framed) {
			return;
		}
	}
	lockShown_ = true;
	wlr_log(WLR_INFO, "Lock is shown on every output");
	if (lockObject_ && !lockedSent_) {
		wlr_session_lock_v1_send_locked(lockObject_);
		lockedSent_ = true;
	}
	server_.emitLockShown();
}

void SessionLock::setOtherLayersEnabled(bool enabled) {
	for (std::uint32_t layer = 0; layer < 4; ++layer) {
		wlr_scene_node_set_enabled(&server_.layerTree(layer)->node, enabled);
	}
	wlr_scene_node_set_enabled(&server_.viewTree()->node, enabled);
	wlr_scene_node_set_enabled(&server_.unmanagedTree()->node, enabled);
}

void SessionLock::focusLockSurface() {
	wlr_surface* target = focusSurface();
	if (!target ||
			server_.seat()->keyboard_state.focused_surface == target) {
		return;
	}
	if (wlr_keyboard* keyboard = wlr_seat_get_keyboard(server_.seat())) {
		wlr_seat_keyboard_notify_enter(server_.seat(), target,
			keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
	} else {
		wlr_keyboard_modifiers modifiers{};
		wlr_seat_keyboard_notify_enter(server_.seat(), target, nullptr, 0,
			&modifiers);
	}
}

void SessionLock::saveFocus(wlr_surface* surface) {
	savedFocusListener_.disconnect();
	savedFocus_ = surface;
	if (surface) {
		savedFocusListener_.connect(surface->events.destroy);
	}
}

void SessionLock::handleSavedFocusDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<SessionLock>(listener);
	self.savedFocusListener_.disconnect();
	self.savedFocus_ = nullptr;
}

void SessionLock::finishUnlock() {
	wlr_log(WLR_INFO, "Unlocking the session");
	locked_ = false;
	lockShown_ = false;
	lockedSent_ = false;
	surfaces_.clear();
	for (const auto& cover : covers_) {
		wlr_scene_node_destroy(&cover->rect->node);
	}
	covers_.clear();
	wlr_scene_node_set_enabled(&tree_->node, false);
	setOtherLayersEnabled(true);
	wlr_seat_keyboard_notify_clear_focus(server_.seat());
	wlr_seat_pointer_notify_clear_focus(server_.seat());
	wlr_surface* previous = savedFocus_;
	saveFocus(nullptr);
	server_.restoreFocusAfterUnlock(previous);
	// The window under the cursor gets pointer enter without a move.
	server_.cursor().refreshFocus();
	server_.sessionUnlocked();
	server_.scheduleFrames();
	server_.emitLockedChanged();
}

void SessionLock::dropLockObject() {
	newSurfaceListener_.disconnect();
	unlockListener_.disconnect();
	lockDestroyListener_.disconnect();
	lockObject_ = nullptr;
	// "locked" belongs to one lock object: a restarted pane-lockscreen
	// must get it again, or it can never unlock.
	lockedSent_ = false;
}

void SessionLock::removeSurface(LockSurface& surface) {
	surfaces_.remove_if(
		[&surface](const auto& item) { return item.get() == &surface; });
	if (locked_) {
		focusLockSurface();
	}
}

void SessionLock::clientGone() {
	// The protocol: a lock client that dies must not unlock the session.
	// Its surfaces go away with it; the black covers stay.
	if (locked_) {
		wlr_log(WLR_ERROR, "pane-lockscreen is gone; the session stays "
			"locked");
	}
}

void SessionLock::handleNewLock(wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<SessionLock>(listener);
	auto* lockObject = static_cast<wlr_session_lock_v1*>(data);
	if (self.lockObject_) {
		wlr_log(WLR_ERROR, "Refusing a second session lock");
		// Sends "finished" because "locked" was never sent for it.
		wlr_session_lock_v1_destroy(lockObject);
		return;
	}
	self.lockObject_ = lockObject;
	self.newSurfaceListener_.connect(lockObject->events.new_surface);
	self.unlockListener_.connect(lockObject->events.unlock);
	self.lockDestroyListener_.connect(lockObject->events.destroy);
	self.server_.lockscreenAttached();
	// pane-lockscreen started on its own (not by lock()) still locks.
	self.lock();
	if (self.lockShown_ && !self.lockedSent_) {
		wlr_session_lock_v1_send_locked(lockObject);
		self.lockedSent_ = true;
	}
}

void SessionLock::handleNewSurface(wl_listener* listener, void* data) {
	auto& self = SignalListener::owner<SessionLock>(listener);
	auto* lockSurface = static_cast<wlr_session_lock_surface_v1*>(data);
	auto item = std::make_unique<LockSurface>(self, lockSurface);
	item->tree = wlr_scene_tree_create(self.tree_);
	if (!item->tree ||
			!wlr_scene_subsurface_tree_create(item->tree, lockSurface->surface)) {
		wlr_log(WLR_ERROR, "Failed to create a lock surface scene tree");
		return;
	}
	item->mapListener.connect(lockSurface->surface->events.map);
	item->destroyListener.connect(lockSurface->events.destroy);
	wlr_box box{};
	wlr_output_layout_get_box(self.server_.outputLayout(), lockSurface->output,
		&box);
	item->place(box);
	self.surfaces_.push_back(std::move(item));
}

void SessionLock::handleUnlock(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<SessionLock>(listener);
	self.finishUnlock();
}

void SessionLock::handleLockDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& self = SignalListener::owner<SessionLock>(listener);
	self.dropLockObject();
	// The surfaces are destroyed with the lock object; do not keep
	// pointers to them. The covers stay while still locked.
	self.surfaces_.clear();
	if (self.locked_) {
		self.server_.lockscreenDetached();
	}
}

} // namespace pane
