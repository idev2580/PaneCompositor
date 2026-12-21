// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/XwaylandView.hpp"

#include "pane/Cursor.hpp"
#include "pane/ExtForeignToplevel.hpp"
#include "pane/ForeignToplevel.hpp"
#include "pane/Server.hpp"
#include "pane/ViewGrab.hpp"
#include "pane/WindowRestoreAnimation.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandManager.hpp"
#include "pane/XwaylandSceneSurface.hpp"

extern "C" {
#include <wlr/xwayland/xwayland.h>
}

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace pane {
namespace {

// X11 window geometry is int16 position / uint16 size (xcb_configure_window).
std::int16_t clampPosition(int value) {
	return static_cast<std::int16_t>(std::clamp(value,
		static_cast<int>(std::numeric_limits<std::int16_t>::min()),
		static_cast<int>(std::numeric_limits<std::int16_t>::max())));
}

std::uint16_t clampSize(int value) {
	return static_cast<std::uint16_t>(std::clamp(value, 1,
		static_cast<int>(std::numeric_limits<std::uint16_t>::max())));
}

} // namespace

XwaylandView::XwaylandView(Server& server, XwaylandManager& manager,
		wlr_xwayland_surface* surface) noexcept
	: server_{server}, manager_{manager}, xsurface_{surface},
	  destroyListener_{this, &XwaylandView::handleDestroy},
	  associateListener_{this, &XwaylandView::handleAssociate},
	  dissociateListener_{this, &XwaylandView::handleDissociate},
	  mapListener_{this, &XwaylandView::handleMap},
	  unmapListener_{this, &XwaylandView::handleUnmap},
	  commitListener_{this, &XwaylandView::handleCommit},
	  mapRequestListener_{this, &XwaylandView::handleMapRequest},
	  requestConfigureListener_{this, &XwaylandView::handleRequestConfigure},
	  requestMoveListener_{this, &XwaylandView::handleRequestMove},
	  requestResizeListener_{this, &XwaylandView::handleRequestResize},
	  requestMaximizeListener_{this, &XwaylandView::handleRequestMaximize},
	  requestFullscreenListener_{this, &XwaylandView::handleRequestFullscreen},
	  requestMinimizeListener_{this, &XwaylandView::handleRequestMinimize},
	  requestActivateListener_{this, &XwaylandView::handleRequestActivate},
	  setTitleListener_{this, &XwaylandView::handleSetTitle},
	  setDecorationsListener_{this, &XwaylandView::handleSetDecorations},
	  setOverrideRedirectListener_{this,
		  &XwaylandView::handleSetOverrideRedirect} {}

std::unique_ptr<XwaylandView> XwaylandView::create(Server& server,
		XwaylandManager& manager, wlr_xwayland_surface* surface) {
	auto view = std::unique_ptr<XwaylandView>{
		new XwaylandView{server, manager, surface}};
	return view->initialize() ? std::move(view) : nullptr;
}

bool XwaylandView::initialize() {
	sceneTree_ = wlr_scene_tree_create(server_.viewTree());
	if (!sceneTree_) return false;
	contentTree_ = wlr_scene_tree_create(sceneTree_);
	if (!contentTree_) return false;
	sceneTree_->node.data = this;
	wlr_scene_node_set_enabled(&sceneTree_->node, false);
	manager_.addView(*this);

	destroyListener_.connect(xsurface_->events.destroy);
	associateListener_.connect(xsurface_->events.associate);
	dissociateListener_.connect(xsurface_->events.dissociate);
	mapRequestListener_.connect(xsurface_->events.map_request);
	requestConfigureListener_.connect(xsurface_->events.request_configure);
	requestMoveListener_.connect(xsurface_->events.request_move);
	requestResizeListener_.connect(xsurface_->events.request_resize);
	requestMaximizeListener_.connect(xsurface_->events.request_maximize);
	requestFullscreenListener_.connect(xsurface_->events.request_fullscreen);
	requestMinimizeListener_.connect(xsurface_->events.request_minimize);
	requestActivateListener_.connect(xsurface_->events.request_activate);
	setTitleListener_.connect(xsurface_->events.set_title);
	setDecorationsListener_.connect(xsurface_->events.set_decorations);
	setOverrideRedirectListener_.connect(
		xsurface_->events.set_override_redirect);
	updateDecoration();
	// Rebuilt after an override-redirect change: the surface may already
	// be associated, even mapped.
	if (xsurface_->surface) associate();
	return true;
}

XwaylandView::~XwaylandView() {
	// Rebuilt as a menu window (reclassify) while mapped: hand focus on and
	// deactivate like a real unmap.
	if (mapped_) onUnmap();
	restoreAnimation_.reset();
	extForeign_.reset();
	foreign_.reset();
	resetCaptureSource();
	if (server_.cursor().grabbedView() == this) {
		server_.cursor().cancelInteractive();
	}
	server_.cursor().forgetTitleBarView(this);
	destroyListener_.disconnect();
	associateListener_.disconnect();
	dissociateListener_.disconnect();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	commitListener_.disconnect();
	mapRequestListener_.disconnect();
	requestConfigureListener_.disconnect();
	requestMoveListener_.disconnect();
	requestResizeListener_.disconnect();
	requestMaximizeListener_.disconnect();
	requestFullscreenListener_.disconnect();
	requestMinimizeListener_.disconnect();
	requestActivateListener_.disconnect();
	setTitleListener_.disconnect();
	setDecorationsListener_.disconnect();
	setOverrideRedirectListener_.disconnect();
	content_.reset();
	titleBar_.reset();
	if (sceneTree_) {
		wlr_scene_node_destroy(&sceneTree_->node);
		sceneTree_ = nullptr;
	}
	manager_.forgetView(*this);
}

pid_t XwaylandView::clientPid() const noexcept {
	return xsurface_ ? xsurface_->pid : 0;
}

std::string XwaylandView::toplevelIdentifier() const {
	return extForeign_ ? extForeign_->identifier() : std::string{};
}

wlr_surface* XwaylandView::surface() const noexcept {
	return xsurface_ ? xsurface_->surface : nullptr;
}

wlr_box XwaylandView::geometry() const noexcept {
	return {0, 0, frameWidth(), contentHeight() + titleHeight()};
}

int XwaylandView::frameWidth() const noexcept {
	return titleHeight() > 0
		? std::max(contentWidth(), XwaylandTitleBar::minimumWidth)
		: contentWidth();
}

const char* XwaylandView::title() const noexcept {
	return xsurface_ ? xsurface_->title : nullptr;
}

// The X11 WM_CLASS class names the application, like an xdg app_id.
const char* XwaylandView::appId() const noexcept {
	return xsurface_ ? xsurface_->class_ : nullptr;
}

wl_signal& XwaylandView::titleChanged() noexcept {
	return xsurface_->events.set_title;
}

wl_signal& XwaylandView::appIdChanged() noexcept {
	return xsurface_->events.set_class;
}

bool XwaylandView::decorated() const noexcept {
	return xsurface_ &&
		xsurface_->decorations == WLR_XWAYLAND_SURFACE_DECORATIONS_ALL &&
		!wlr_xwayland_surface_has_window_type(xsurface_,
			WLR_XWAYLAND_NET_WM_WINDOW_TYPE_SPLASH);
}

int XwaylandView::titleHeight() const noexcept {
	return titleBar_ && !fullscreen_ ? XwaylandTitleBar::height : 0;
}

int XwaylandView::contentWidth() const noexcept {
	if (content_ && content_->width() > 0) return content_->width();
	return xsurface_ ? manager_.toLayoutSize(xsurface_->width) : 1;
}

int XwaylandView::contentHeight() const noexcept {
	if (content_ && content_->height() > 0) return content_->height();
	return xsurface_ ? manager_.toLayoutSize(xsurface_->height) : 1;
}

int XwaylandView::xSpan(int start, int length) const noexcept {
	// Both edges converted, like XwaylandOutputs and the work area: a
	// maximized or fullscreen window then matches its X11 monitor exactly.
	return std::max(1, manager_.toX(start + length) - manager_.toX(start));
}

void XwaylandView::configureContent(int width, int height) {
	configureX(xSpan(sceneTree_->node.x, std::max(1, width)),
		xSpan(sceneTree_->node.y + titleHeight(), std::max(1, height)));
}

void XwaylandView::configureX(int width, int height) {
	if (!xsurface_) return;
	wlr_xwayland_surface_configure(xsurface_,
		clampPosition(manager_.toX(sceneTree_->node.x)),
		clampPosition(manager_.toX(sceneTree_->node.y + titleHeight())),
		clampSize(width), clampSize(height));
}

void XwaylandView::placeFrame(const wlr_box& frame) {
	wlr_scene_node_set_position(&sceneTree_->node, frame.x, frame.y);
	configureContent(std::max(1, frame.width),
		std::max(1, frame.height - titleHeight()));
}

void XwaylandView::requestSize(int width, int height) {
	int layoutWidth = std::max(1, width);
	// A frame width up to the title bar minimum is title bar overhang, not
	// window width (geometry() reports the wider of the two).
	if (titleHeight() > 0 && layoutWidth <= XwaylandTitleBar::minimumWidth &&
			layoutWidth > contentWidth()) {
		layoutWidth = contentWidth();
	}
	const int layoutHeight = std::max(1, height - titleHeight());
	// Keep the X11 size of a dimension the grab did not change, so a
	// one-sided resize does not nudge the other side by a rounding pixel.
	int xWidth = layoutWidth == contentWidth() && xsurface_->width > 0
		? xsurface_->width : xSpan(sceneTree_->node.x, layoutWidth);
	int xHeight = layoutHeight == contentHeight() && xsurface_->height > 0
		? xsurface_->height
		: xSpan(sceneTree_->node.y + titleHeight(), layoutHeight);
	if (const xcb_size_hints_t* hints = xsurface_->size_hints;
			hints && (hints->flags & XCB_ICCCM_SIZE_HINT_P_MIN_SIZE) != 0U) {
		xWidth = std::max(xWidth, static_cast<int>(hints->min_width));
		xHeight = std::max(xHeight, static_cast<int>(hints->min_height));
	}
	configureX(xWidth, xHeight);
}

wlr_output* XwaylandView::currentOutput() const noexcept {
	const wlr_box frame = geometry();
	auto* output = wlr_output_layout_output_at(server_.outputLayout(),
		sceneTree_->node.x + frame.width / 2.0,
		sceneTree_->node.y + frame.height / 2.0);
	return output ? output
		: wlr_output_layout_get_center_output(server_.outputLayout());
}

void XwaylandView::focus(wlr_surface* surface) {
	if (!mapped_ || !surface) return;
	// An exclusive layer surface (e.g. the polkit dialog) keeps the
	// keyboard; windows cannot take it until that surface unmaps.
	if (server_.exclusiveKeyboardSurface()) return;
	wlr_surface* previous = server_.seat()->keyboard_state.focused_surface;
	if (previous == surface) {
		wlr_scene_node_raise_to_top(&sceneTree_->node);
		// Keyboard focus can already be here when the window was rebuilt
		// (override-redirect turned off) without being activated.
		if (!active_) setActive(true);
		return;
	}
	if (View* previousView = server_.viewForSurface(previous)) {
		previousView->setActive(false);
	}
	wlr_scene_node_raise_to_top(&sceneTree_->node);
	setActive(true);
	// ICCCM "No Input" windows never take keyboard input.
	if (wlr_xwayland_surface_icccm_input_model(xsurface_) ==
			WLR_ICCCM_INPUT_MODEL_NONE) {
		return;
	}
	if (wlr_keyboard* keyboard = wlr_seat_get_keyboard(server_.seat())) {
		wlr_seat_keyboard_notify_enter(server_.seat(), surface,
			keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
	} else {
		wlr_keyboard_modifiers modifiers{};
		wlr_seat_keyboard_notify_enter(server_.seat(), surface, nullptr, 0,
			&modifiers);
	}
}

void XwaylandView::setActive(bool active) {
	const bool changed = active_ != active;
	active_ = active;
	if (xsurface_) {
		// Globally Active windows decide themselves whether to take focus
		// (wlroots documentation of wlr_xwayland_surface_offer_focus).
		if (active && wlr_xwayland_surface_icccm_input_model(xsurface_) ==
				WLR_ICCCM_INPUT_MODEL_GLOBAL) {
			wlr_xwayland_surface_offer_focus(xsurface_);
		} else {
			wlr_xwayland_surface_activate(xsurface_, active);
		}
	}
	if (foreign_) foreign_->setActive(active);
	updateTitleBar();
	if (changed) server_.emitWindowsChanged();
}

void XwaylandView::close() {
	if (xsurface_) wlr_xwayland_surface_close(xsurface_);
}

void XwaylandView::setPosition(int x, int y) {
	if (!fullscreen_) {
		// Same rule as xdg windows: keep the top edge (the title bar) out
		// from under a panel reserved at the top of the output.
		double outputX = 0.0;
		double outputY = 0.0;
		wlr_output_layout_closest_point(server_.outputLayout(), nullptr,
			x + geometry().width / 2.0, y, &outputX, &outputY);
		if (auto* output = wlr_output_layout_output_at(server_.outputLayout(),
				outputX, outputY)) {
			wlr_box fullArea{};
			wlr_output_layout_get_box(server_.outputLayout(), output, &fullArea);
			const auto workArea = server_.placementArea(output);
			if (workArea.y > fullArea.y) y = std::max(y, workArea.y);
			// The compositor-drawn title bar is the only handle on an
			// undecorated X11 window: never let it go above the output,
			// e.g. when the client asks for y = 0 for its own top edge.
			if (titleHeight() > 0) y = std::max(y, fullArea.y);
		}
	}
	wlr_scene_node_set_position(&sceneTree_->node, x, y);
	notifyBoundsChanged(server_);
	if (xsurface_) {
		wlr_xwayland_surface_configure(xsurface_,
			clampPosition(manager_.toX(x)),
			clampPosition(manager_.toX(y + titleHeight())),
			clampSize(xsurface_->width), clampSize(xsurface_->height));
	}
}

void XwaylandView::clearSnap() {
	unpairSnap();
	snap_.reset();
	configuredSnap_.reset();
}

void XwaylandView::prepareSnap() {
	if (!maximized_ && !configuredSnap_) {
		auto frame = geometry();
		frame.x = sceneTree_->node.x;
		frame.y = sceneTree_->node.y;
		frame.width = contentWidth();
		restoreGeometry_ = frame;
	}
	restoreAnimation_.reset();
	wlr_scene_node_set_enabled(&sceneTree_->node, mapped_ && !minimized_);
	maximized_ = false;
	wlr_xwayland_surface_set_maximized(xsurface_, false, false);
}

void XwaylandView::applySnap(bool, wlr_output* output) {
	if (!snap_) return;
	configuredSnap_ = snap_;
	auto area = server_.placementArea(output);
	const auto span = snapSpan(area.x, area.width, *snap_, snapLeftFraction(*snap_));
	area.x = span.x;
	area.width = span.width;
	placeFrame(area);
	updateTitleBar();
	if (foreign_) foreign_->update();
}

void XwaylandView::refreshLayout() {
	if (!mapped_) return;
	if (fullscreen_) {
		wlr_box box{};
		wlr_output_layout_get_box(server_.outputLayout(), currentOutput(), &box);
		if (!wlr_box_empty(&box)) placeFrame(box);
	} else if (snap_) {
		applySnap(false, currentOutput());
	} else if (maximized_) {
		placeFrame(server_.placementArea(currentOutput()));
	} else {
		setPosition(sceneTree_->node.x, sceneTree_->node.y);
	}
}

void XwaylandView::maximize(wlr_output* output) {
	if (!mapped_ || fullscreen_) return;
	if (restoreAnimation_) {
		restoreAnimation_.reset();
		wlr_scene_node_set_enabled(&sceneTree_->node, mapped_ && !minimized_);
	}
	if (!maximized_ && !snap_) {
		wlr_box frame = geometry();
		frame.x = sceneTree_->node.x;
		frame.y = sceneTree_->node.y;
		// placeFrame() sizes the X11 window to the frame width: keep the
		// window's own width, not a wider minimum title bar.
		frame.width = contentWidth();
		restoreGeometry_ = frame;
	}
	if (server_.cursor().grabbedView() == this) {
		server_.cursor().cancelInteractive();
	}
	clearSnap();
	maximized_ = true;
	wlr_xwayland_surface_set_maximized(xsurface_, true, true);
	placeFrame(server_.placementArea(output ? output : currentOutput()));
	updateTitleBar();
	if (foreign_) foreign_->update();
}

void XwaylandView::unmaximize() {
	if (!maximized_ && !snap_) return;
	clearSnap();
	const wlr_box target = normalGeometry();
	maximized_ = false;
	restoreGeometry_.reset();
	wlr_xwayland_surface_set_maximized(xsurface_, false, false);
	placeFrame(target);
	updateTitleBar();
	if (foreign_) foreign_->update();
}

void XwaylandView::setMaximized(bool maximized) {
	if (!mapped_ || fullscreen_) return;
	if (maximized == maximized_) {
		// Keep _NET_WM_STATE in step when the client asked for a state it
		// already has.
		wlr_xwayland_surface_set_maximized(xsurface_, maximized, maximized);
		return;
	}
	if (maximized) {
		maximize(currentOutput());
	} else {
		unmaximize();
	}
}

void XwaylandView::setFullscreen(bool fullscreen) {
	if (!mapped_ || fullscreen == fullscreen_) {
		if (xsurface_) wlr_xwayland_surface_set_fullscreen(xsurface_, fullscreen_);
		return;
	}
	if (server_.cursor().grabbedView() == this) {
		server_.cursor().cancelInteractive();
	}
	restoreAnimation_.reset();
	wlr_xwayland_surface_set_fullscreen(xsurface_, fullscreen);
	if (fullscreen) {
		wlr_box frame = geometry();
		frame.x = sceneTree_->node.x;
		frame.y = sceneTree_->node.y;
		frame.width = contentWidth();
		fullscreenRestore_ = snap_ ? normalGeometry() : frame;
		if (snap_) { clearSnap(); restoreGeometry_.reset(); }
		wlr_output* output = currentOutput();
		fullscreen_ = true;
		wlr_scene_node_set_position(&contentTree_->node, 0, 0);
		updateTitleBar();
		wlr_box box{};
		wlr_output_layout_get_box(server_.outputLayout(), output, &box);
		if (!wlr_box_empty(&box)) placeFrame(box);
	} else {
		fullscreen_ = false;
		wlr_scene_node_set_position(&contentTree_->node, 0, titleHeight());
		updateTitleBar();
		if (maximized_) {
			placeFrame(server_.placementArea(currentOutput()));
		} else if (fullscreenRestore_) {
			placeFrame(*fullscreenRestore_);
		}
		fullscreenRestore_.reset();
	}
	wlr_scene_node_set_enabled(&sceneTree_->node, mapped_ && !minimized_);
	if (foreign_) foreign_->update();
}

void XwaylandView::setMinimized(bool minimized) {
	if (!mapped_ || minimized_ == minimized) return;
	if (minimized) unpairSnap();
	minimized_ = minimized;
	wlr_xwayland_surface_set_minimized(xsurface_, minimized);
	if (minimized) {
		if (server_.cursor().grabbedView() == this) {
			server_.cursor().cancelInteractive();
		}
		wlr_scene_node_set_enabled(&sceneTree_->node, false);
		if (foreign_) foreign_->update();
		if (server_.viewForSurface(
				server_.seat()->keyboard_state.focused_surface) == this) {
			server_.clearFocus();
		}
	} else {
		wlr_scene_node_set_enabled(&sceneTree_->node, !restoring());
		if (foreign_) foreign_->update();
		focus(surface());
	}
}

void XwaylandView::centerOnOutput() {
	if (!mapped_) return;
	if (fullscreen_) {
		focus(surface());
		return;
	}
	setMinimized(false);
	const wlr_box area = server_.placementArea(currentOutput());
	// geometry() follows the committed buffer, which still has the
	// maximized size right after unmaximize(): use the size asked for.
	const wlr_box frame = (maximized_ || snap_) ? normalGeometry() : geometry();
	unmaximize();
	setPosition(area.x + std::max(0, (area.width - frame.width) / 2),
		area.y + std::max(0, (area.height - frame.height) / 2));
	focus(surface());
}

wlr_box XwaylandView::normalGeometry() const {
	if (restoreGeometry_) return *restoreGeometry_;
	// A client may have started maximized, without a previous normal size.
	const wlr_box area = server_.placementArea(currentOutput());
	return {area.x, area.y, std::max(1, area.width * 2 / 3),
		std::max(1, area.height * 2 / 3)};
}

bool XwaylandView::restoring() const noexcept {
	return restoreAnimation_ && restoreAnimation_->active();
}

void XwaylandView::restoreForDrag(int x, int y) {
	if (!restoresOnDrag()) return;
	clearSnap();
	wlr_box from = geometry();
	from.x = sceneTree_->node.x;
	from.y = sceneTree_->node.y;
	wlr_box target = normalGeometry();
	target.x = x;
	target.y = y;
	restoreAnimation_.reset();
	maximized_ = false;
	restoreGeometry_.reset();
	wlr_xwayland_surface_set_maximized(xsurface_, false, false);
	// Tell the client first, then prepare the visual transition, like xdg
	// windows do.
	placeFrame(target);
	restoreAnimation_ = WindowRestoreAnimation::create(server_, *this, from,
		target);
	updateTitleBar();
	if (foreign_) foreign_->update();
	moveForDrag(x, y);
}

void XwaylandView::moveForDrag(int x, int y) {
	setPosition(x, y);
	if (restoring()) {
		restoreAnimation_->moveTarget(sceneTree_->node.x, sceneTree_->node.y);
	}
}

void XwaylandView::finishRestoreAnimation() {
	if (restoring() && restoreAnimation_->finished()) {
		restoreAnimation_->hide();
		wlr_scene_node_set_enabled(&sceneTree_->node, mapped_ && !minimized_);
	}
}

void XwaylandView::handleScaleChange() {
	if (!content_) {
		// Placed but not shown yet: keep X11's idea of the position.
		if (placed_) configureX(xsurface_->width, xsurface_->height);
		updateTitleBar();
		return;
	}
	if (content_->scale() == manager_.scale()) {
		// Only the output scale may have changed: redraw the title bar.
		updateTitleBar();
		return;
	}
	// Keep the layout size: the window gets more or fewer X11 pixels.
	const int width = contentWidth();
	const int height = contentHeight();
	if (content_) content_->setScale(manager_.scale());
	updateTitleBar();
	if (!mapped_) return;
	if (fullscreen_ || maximized_) {
		refreshLayout();
	} else {
		configureContent(width, height);
	}
}

bool XwaylandView::ownsTitleBar(const wlr_scene_node* node) const noexcept {
	return titleBar_ && titleBar_->contains(node);
}

XwaylandTitleBar::Part XwaylandView::titleBarPartAt(double lx,
		double ly) const noexcept {
	if (!titleBar_ || titleHeight() == 0 || !mapped_) {
		return XwaylandTitleBar::Part::None;
	}
	return titleBar_->partAt(lx - sceneTree_->node.x, ly - sceneTree_->node.y);
}

void XwaylandView::pressTitleBarButton(XwaylandTitleBar::Part part) {
	switch (part) {
	case XwaylandTitleBar::Part::Minimize:
		setMinimized(true);
		break;
	case XwaylandTitleBar::Part::Maximize:
		setMaximized(!maximized_);
		break;
	case XwaylandTitleBar::Part::Close:
		close();
		break;
	case XwaylandTitleBar::Part::Drag:
	case XwaylandTitleBar::Part::None:
		break;
	}
}

void XwaylandView::updateDecoration() {
	const bool wanted = decorated();
	if (wanted == static_cast<bool>(titleBar_)) {
		updateTitleBar();
		return;
	}
	// Keep the X11 window where it is; the frame grows or shrinks upwards.
	const int contentY = sceneTree_->node.y + titleHeight();
	if (wanted) {
		titleBar_ = std::make_unique<XwaylandTitleBar>(sceneTree_);
	} else {
		titleBar_.reset();
	}
	wlr_scene_node_set_position(&contentTree_->node, 0, titleHeight());
	updateTitleBar();
	if (!mapped_) return;
	if (maximized_ || fullscreen_) {
		refreshLayout();
	} else {
		setPosition(sceneTree_->node.x, contentY - titleHeight());
	}
}

void XwaylandView::updateTitleBar() {
	if (!titleBar_) return;
	titleBar_->setEnabled(!fullscreen_);
	const char* text = title();
	titleBar_->update(frameWidth(), text ? text : "", active_, maximized_,
		manager_.outputScale());
}

void XwaylandView::placeInitially() {
	wlr_output* output = nullptr;
	const XwaylandView* parent = nullptr;
	if (xsurface_->parent) {
		if (View* view = server_.viewForSurface(xsurface_->parent->surface)) {
			parent = dynamic_cast<const XwaylandView*>(view);
		}
	}
	if (parent && parent->mapped()) output = parent->currentOutput();
	const wlr_box area = server_.placementArea(output);
	const int width = std::min(manager_.toLayoutSize(xsurface_->width),
		std::max(1, area.width));
	const int height = std::min(manager_.toLayoutSize(xsurface_->height),
		std::max(1, area.height - titleHeight()));
	const int frameHeight = height + titleHeight();
	wlr_box frame{area.x + std::max(0, (area.width - width) / 2),
		area.y + std::max(0, (area.height - frameHeight) / 2), width,
		frameHeight};
	if (parent && parent->mapped()) {
		// Dialogs open centred over their parent window.
		const wlr_box parentFrame = parent->geometry();
		frame.x = parent->sceneTree()->node.x +
			(parentFrame.width - width) / 2;
		frame.y = parent->sceneTree()->node.y +
			(parentFrame.height - frameHeight) / 2;
		frame.x = std::clamp(frame.x, area.x,
			std::max(area.x, area.x + area.width - width));
		frame.y = std::clamp(frame.y, area.y,
			std::max(area.y, area.y + area.height - frameHeight));
	}
	placeFrame(frame);
	placed_ = true;
}

void XwaylandView::associate() {
	content_ = XwaylandSceneSurface::create(contentTree_, xsurface_->surface,
		manager_.scale());
	if (!content_) {
		wlr_log(WLR_ERROR, "Failed to show an X11 window in the scene");
	}
	mapListener_.connect(xsurface_->surface->events.map);
	unmapListener_.connect(xsurface_->surface->events.unmap);
	commitListener_.connect(xsurface_->surface->events.commit);
	if (xsurface_->surface->mapped) onMap();
}

void XwaylandView::dissociate() {
	if (mapped_) onUnmap();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	commitListener_.disconnect();
	content_.reset();
}

void XwaylandView::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	view.dissociate();
	Server& server = view.server_;
	// wlroots requires every listener to be gone before it frees the
	// surface; the destructor disconnects them.
	server.removeView(view);
}

void XwaylandView::handleAssociate(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandView>(listener).associate();
}

void XwaylandView::handleDissociate(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandView>(listener).dissociate();
}

void XwaylandView::handleMapRequest(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	// Place the window before X11 maps it, so it appears where it belongs.
	if (!view.placed_) view.placeInitially();
}

void XwaylandView::handleMap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandView>(listener).onMap();
}

void XwaylandView::onMap() {
	auto& view = *this;
	if (view.mapped_) return;
	if (!view.placed_) view.placeInitially();
	else view.configureX(view.xsurface_->width, view.xsurface_->height);
	view.mapped_ = true;
	view.foreign_ = ForeignToplevel::create(view.server_, view,
		view.server_.foreignToplevelManager());
	view.extForeign_ = ExtForeignToplevel::create(view.server_, view,
		view.server_.extForeignToplevelList());
	wlr_scene_node_set_enabled(&view.sceneTree_->node, true);
	view.updateTitleBar();
	if (view.xsurface_->fullscreen) {
		view.setFullscreen(true);
	} else if (view.xsurface_->maximized_horz || view.xsurface_->maximized_vert) {
		view.maximize(view.currentOutput());
	}
	view.focus(view.surface());
	view.server_.emitWindowsChanged();
}

void XwaylandView::handleUnmap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandView>(listener).onUnmap();
}

void XwaylandView::onUnmap() {
	auto& view = *this;
	if (!view.mapped_) return;
	view.extForeign_.reset();
	view.foreign_.reset();
	view.mapped_ = false;
	view.placed_ = false;
	view.active_ = false;
	view.restoreAnimation_.reset();
	view.clearSnap();
	view.maximized_ = false;
	view.fullscreen_ = false;
	view.minimized_ = false;
	view.restoreGeometry_.reset();
	view.fullscreenRestore_.reset();
	wlr_scene_node_set_position(&view.contentTree_->node, 0, view.titleHeight());
	wlr_scene_node_set_enabled(&view.sceneTree_->node, false);
	if (view.server_.cursor().grabbedView() == &view) {
		view.server_.cursor().cancelInteractive();
	}
	view.server_.cursor().forgetTitleBarView(&view);
	if (view.server_.viewForSurface(
			view.server_.seat()->keyboard_state.focused_surface) == &view) {
		view.server_.clearFocus();
	}
	view.server_.emitWindowsChanged();
}

void XwaylandView::handleCommit(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	view.updateTitleBar();
	view.notifyBoundsChanged(view.server_);
	if (view.restoring() && view.xsurface_->surface &&
			view.xsurface_->surface->current.width == view.xsurface_->width &&
			view.xsurface_->surface->current.height == view.xsurface_->height) {
		// The client drew the restored size.
		view.restoreAnimation_->useRestoredContent();
	}
}

void XwaylandView::handleRequestConfigure(wl_listener* listener, void* data) {
	auto& view = SignalListener::owner<XwaylandView>(listener);
	auto* event = static_cast<wlr_xwayland_surface_configure_event*>(data);
	if (!view.mapped_) {
		if (view.placed_) {
			// Already placed (map_request came first): keep that position,
			// so X11 and the screen agree where the window is.
			view.configureX(event->width, event->height);
		} else {
			wlr_xwayland_surface_configure(view.xsurface_, event->x, event->y,
				event->width, event->height);
		}
		return;
	}
	if (view.snap_ || view.maximized_ || view.fullscreen_) {
		// The compositor decides the size: answer with the current one.
		view.refreshLayout();
		return;
	}
	// A floating window may move and resize itself; the top-edge rule of
	// setPosition() still applies.
	view.setPosition(static_cast<int>(std::lround(view.manager_.toLayout(event->x))),
		static_cast<int>(std::lround(view.manager_.toLayout(event->y))) -
			view.titleHeight());
	wlr_xwayland_surface_configure(view.xsurface_, view.xsurface_->x,
		view.xsurface_->y, clampSize(event->width), clampSize(event->height));
}

void XwaylandView::handleRequestMove(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	if (!view.mapped_) return;
	beginViewRequestGrab(view.server_, view, view.manager_.seatClient(), 0,
		CursorMode::Move, 0);
}

void XwaylandView::handleRequestResize(wl_listener* listener, void* data) {
	auto& view = SignalListener::owner<XwaylandView>(listener);
	auto* event = static_cast<wlr_xwayland_resize_event*>(data);
	if (!view.mapped_) return;
	beginViewRequestGrab(view.server_, view, view.manager_.seatClient(), 0,
		CursorMode::Resize, event->edges);
}

void XwaylandView::handleRequestMaximize(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	// wlroots updated the _NET_WM_STATE fields before emitting this.
	view.setMaximized(view.xsurface_->maximized_horz ||
		view.xsurface_->maximized_vert);
}

void XwaylandView::handleRequestFullscreen(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	view.setFullscreen(view.xsurface_->fullscreen);
}

void XwaylandView::handleRequestMinimize(wl_listener* listener, void* data) {
	auto& view = SignalListener::owner<XwaylandView>(listener);
	auto* event = static_cast<wlr_xwayland_minimize_event*>(data);
	view.setMinimized(event->minimize);
}

void XwaylandView::handleRequestActivate(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	if (!view.mapped_) return;
	view.setMinimized(false);
	view.focus(view.surface());
}

void XwaylandView::handleSetTitle(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandView>(listener).updateTitleBar();
}

void XwaylandView::handleSetDecorations(wl_listener* listener, void* data) {
	static_cast<void>(data);
	SignalListener::owner<XwaylandView>(listener).updateDecoration();
}

void XwaylandView::handleSetOverrideRedirect(wl_listener* listener,
		void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XwaylandView>(listener);
	// Destroys this object: nothing may touch `view` afterwards.
	view.manager_.reclassify(view.xsurface_);
}

} // namespace pane
