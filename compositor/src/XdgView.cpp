#include "pane/XdgView.hpp"

#include "pane/Cursor.hpp"
#include "pane/ForeignToplevel.hpp"
#include "pane/WindowRestoreAnimation.hpp"
#include "pane/Server.hpp"
#include "pane/ViewGrab.hpp"
#include "pane/Wlroots.hpp"

#include <algorithm>

namespace pane {
namespace {

// xdg_toplevel tiled_left/right/top/bottom states exist since version 2.
constexpr int tiledStatesSinceVersion = 2;
// Narrowest a snapped window gets, whatever the client allows, so its inner
// edge stays visible and reachable for resizing back.
constexpr int minimumSnapWidth = 120;

// A finger on a client-side title bar easily lands in its thin top resize
// margin, which turned touch drags toward the maximize trigger into height
// changes. A touch-driven resize of the top edge alone becomes a move.
bool touchTopResizeAsMove(CursorMode mode, std::uint32_t edges) {
	return mode == CursorMode::Resize && edges == WLR_EDGE_TOP;
}

void beginTouchGrab(Server& server, View& view, CursorMode mode,
	std::uint32_t edges, double lx, double ly, std::int32_t seatId,
	std::uint32_t serial) {
	if (touchTopResizeAsMove(mode, edges)) {
		mode = CursorMode::Move;
		edges = 0;
	}
	server.cursor().beginTouchInteractive(view, mode, edges, lx, ly, seatId,
		serial);
}

// Resolves an xdg move/resize request to its driving input. Touch wins
// when the request quotes a live touch serial, or when no pointer
// button is held and exactly one finger owned by the requesting client
// is down (stale or synthesized serials). Otherwise the pointer focus
// check decides, exactly as before.
void beginRequestGrab(Server& server, View& view, wlr_seat_client* seat,
	std::uint32_t serial, CursorMode mode, std::uint32_t edges) {
	const char* what = mode == CursorMode::Move ? "move" : "resize";
	if (server.cursor().isActiveGrabFor(&view, mode, edges, serial) ||
		(touchTopResizeAsMove(mode, edges) &&
			server.cursor().isActiveGrabFor(&view, CursorMode::Move, 0, serial))) {
		wlr_log(WLR_DEBUG, "xdg %s serial=%u edges=%u: duplicate ignored",
			what, serial, edges);
		return;
	}
	double lx = 0.0, ly = 0.0;
	std::int32_t seatId = -1;
	if (server.touchPressOrigin(serial, seat, lx, ly, seatId) &&
		wlr_seat_touch_get_point(server.seat(), seatId)) {
		// Prefer the live finger position over the down position: the
		// request may arrive after the finger already moved.
		double liveX = lx, liveY = ly;
		if (server.touchPointPosition(seatId, liveX, liveY)) {
			lx = liveX;
			ly = liveY;
		}
		wlr_log(WLR_DEBUG, "xdg %s serial=%u edges=%u: touch grab",
			what, serial, edges);
		beginTouchGrab(server, view, mode, edges, lx, ly, seatId, serial);
		return;
	}
	wlr_seat_client* owner = nullptr;
	if (server.seat()->pointer_state.button_count == 0 &&
		server.soleTouchPoint(seatId, owner, lx, ly) && owner == seat &&
		wlr_seat_touch_get_point(server.seat(), seatId)) {
		wlr_log(WLR_DEBUG, "xdg %s serial=%u edges=%u: sole-finger grab",
			what, serial, edges);
		beginTouchGrab(server, view, mode, edges, lx, ly, seatId, serial);
		return;
	}
	if (seat == server.seat()->pointer_state.focused_client) {
		wlr_log(WLR_DEBUG, "xdg %s serial=%u edges=%u: pointer grab",
			what, serial, edges);
		server.cursor().beginInteractive(view, mode, edges, serial);
		return;
	}
	wlr_log(WLR_DEBUG, "xdg %s serial=%u edges=%u: denied", what, serial,
		edges);
}

} // namespace

XdgView::XdgView(Server& server, wlr_xdg_toplevel* toplevel) noexcept
	: server_{server}, toplevel_{toplevel},
	  mapListener_{this, &XdgView::handleMap},
	  unmapListener_{this, &XdgView::handleUnmap},
	  commitListener_{this, &XdgView::handleCommit},
	  destroyListener_{this, &XdgView::handleDestroy},
	  requestMoveListener_{this, &XdgView::handleRequestMove},
	  requestResizeListener_{this, &XdgView::handleRequestResize},
	  requestMaximizeListener_{this, &XdgView::handleRequestMaximize},
	  requestFullscreenListener_{this, &XdgView::handleRequestFullscreen},
	  requestMinimizeListener_{this, &XdgView::handleRequestMinimize} {}

std::unique_ptr<XdgView> XdgView::create(Server& server,
		wlr_xdg_toplevel* toplevel) {
	auto view = std::unique_ptr<XdgView>{new XdgView{server, toplevel}};
	return view->initialize() ? std::move(view) : nullptr;
}

bool XdgView::initialize() {
	sceneTree_ = wlr_scene_xdg_surface_create(server_.viewTree(),
		toplevel_->base);
	if (!sceneTree_) {
		return false;
	}
	sceneTree_->node.data = this;
	toplevel_->base->data = sceneTree_;
	wlr_scene_node_set_enabled(&sceneTree_->node, false);

	mapListener_.connect(toplevel_->base->surface->events.map);
	unmapListener_.connect(toplevel_->base->surface->events.unmap);
	commitListener_.connect(toplevel_->base->surface->events.commit);
	destroyListener_.connect(toplevel_->events.destroy);
	requestMoveListener_.connect(toplevel_->events.request_move);
	requestResizeListener_.connect(toplevel_->events.request_resize);
	requestMaximizeListener_.connect(toplevel_->events.request_maximize);
	requestFullscreenListener_.connect(toplevel_->events.request_fullscreen);
	requestMinimizeListener_.connect(toplevel_->events.request_minimize);
	return true;
}

XdgView::~XdgView() {
	unpairSnap();
	if (toplevel_) toplevel_->base->data = nullptr;
	restoreAnimation_.reset();
	foreign_.reset();
	mapListener_.disconnect();
	unmapListener_.disconnect();
	commitListener_.disconnect();
	destroyListener_.disconnect();
	requestMoveListener_.disconnect();
	requestResizeListener_.disconnect();
	requestMaximizeListener_.disconnect();
	requestFullscreenListener_.disconnect();
	requestMinimizeListener_.disconnect();
	if (sceneTree_) {
		wlr_scene_node_destroy(&sceneTree_->node);
		sceneTree_ = nullptr;
	}
}

wlr_surface* XdgView::surface() const noexcept {
	return toplevel_ ? toplevel_->base->surface : nullptr;
}

wlr_box XdgView::geometry() const noexcept {
	return toplevel_ ? toplevel_->base->geometry : wlr_box{};
}

const char* XdgView::title() const noexcept {
	return toplevel_ ? toplevel_->title : nullptr;
}

const char* XdgView::appId() const noexcept {
	return toplevel_ ? toplevel_->app_id : nullptr;
}

wl_signal& XdgView::titleChanged() noexcept {
	return toplevel_->events.set_title;
}

wl_signal& XdgView::appIdChanged() noexcept {
	return toplevel_->events.set_app_id;
}

bool XdgView::maximizeScheduled() const noexcept {
	return toplevel_->scheduled.maximized;
}

bool XdgView::fullscreenScheduled() const noexcept {
	return toplevel_->scheduled.fullscreen;
}

bool XdgView::maximizedState() const noexcept {
	return toplevel_->current.maximized;
}

bool XdgView::fullscreenState() const noexcept {
	return toplevel_->current.fullscreen;
}

void XdgView::requestSize(int width, int height) {
	wlr_xdg_toplevel_set_size(toplevel_, width, height);
}

void XdgView::focus(wlr_surface* surface) {
	if (!mapped_) {
		return;
	}
	// An exclusive layer surface (e.g. the polkit dialog) keeps the
	// keyboard; windows cannot take it until that surface unmaps. While
	// the session is locked, only the lock screen gets the keyboard.
	if (server_.sessionLocked() || server_.exclusiveKeyboardSurface()) {
		return;
	}
	wlr_surface* previous = server_.seat()->keyboard_state.focused_surface;
	if (previous == surface) {
		wlr_scene_node_raise_to_top(&sceneTree_->node);
		return;
	}
	if (View* previousView = server_.viewForSurface(previous)) {
		previousView->setActive(false);
	}
	wlr_scene_node_raise_to_top(&sceneTree_->node);
	setActive(true);

	if (wlr_keyboard* keyboard = wlr_seat_get_keyboard(server_.seat())) {
		wlr_seat_keyboard_notify_enter(server_.seat(), surface,
			keyboard->keycodes, keyboard->num_keycodes, &keyboard->modifiers);
	} else {
		wlr_keyboard_modifiers modifiers{};
		wlr_seat_keyboard_notify_enter(server_.seat(), surface, nullptr, 0,
			&modifiers);
	}
}

void XdgView::setActive(bool active) {
	wlr_xdg_toplevel_set_activated(toplevel_, active);
	if (foreign_) foreign_->setActive(active);
}

void XdgView::close() {
	if (toplevel_) {
		wlr_xdg_toplevel_send_close(toplevel_);
	}
}

void XdgView::setPosition(int x, int y) {
	if (!fullscreen_) {
		// Use the window's top edge, including proposals above the output,
		// so dragging under a panel cannot hide the title bar behind it.
		double outputX = 0.0;
		double outputY = 0.0;
		wlr_output_layout_closest_point(server_.outputLayout(), nullptr,
			x + toplevel_->base->geometry.width / 2.0, y, &outputX, &outputY);
		if (auto* output = wlr_output_layout_output_at(server_.outputLayout(), outputX, outputY)) {
			wlr_box fullArea{};
			wlr_output_layout_get_box(server_.outputLayout(), output, &fullArea);
			const auto workArea = server_.placementArea(output);
			if (workArea.y > fullArea.y) y = std::max(y, workArea.y);
		}
	}
	wlr_scene_node_set_position(&sceneTree_->node, x, y);
}

void XdgView::applyPosition() {
	if (!pendingGeometry_ ||
			static_cast<std::int32_t>(toplevel_->base->current.configure_serial - layoutSerial_) < 0) {
		return;
	}
	// The XDG scene helper already offsets client-side decoration geometry.
	setPosition(pendingGeometry_->x, pendingGeometry_->y);
	wlr_log(WLR_DEBUG, "Placed toplevel at (%d,%d), configured size %dx%d",
		sceneTree_->node.x, sceneTree_->node.y,
		pendingGeometry_->width, pendingGeometry_->height);
	pendingGeometry_.reset();
	restoreFromDrag_ = false;
	finishRestoreAnimation();
	if (!managedLayout()) restoreGeometry_.reset();
}

void XdgView::refreshLayout() {
	if (toplevel_->base->initialized && managedLayout()) {
		configureLayout(false);
	} else if (mapped_) {
		setPosition(sceneTree_->node.x, sceneTree_->node.y);
	}
}

void XdgView::maximize(wlr_output* output) {
	if (!mapped_ || fullscreen_) return;
	toplevel_->requested.maximized = true;
	configureLayout(true, output);
}

void XdgView::setMaximized(bool maximized) {
	if (!mapped_ || fullscreen_) return;
	if (toplevel_->requested.maximized == maximized) return;
	toplevel_->requested.maximized = maximized;
	configureLayout();
}

void XdgView::setMinimized(bool minimized) {
	if (!mapped_ || minimized_ == minimized) return;
	minimized_ = minimized;
	if (minimized) {
		unpairSnap();
		if (server_.cursor().grabbedView() == this) {
			server_.cursor().cancelInteractive();
		}
		wlr_scene_node_set_enabled(&sceneTree_->node, false);
		if (foreign_) foreign_->update();
		if (server_.viewForSurface(server_.seat()->keyboard_state.focused_surface) == this) {
			server_.focusNext(this);
		}
	} else {
		wlr_scene_node_set_enabled(&sceneTree_->node, true);
		if (foreign_) foreign_->update();
		focus(toplevel_->base->surface);
	}
}

void XdgView::centerOnOutput() {
	if (!mapped_) return;
	if (fullscreen_) {
		focus(toplevel_->base->surface);
		return;
	}
	setMinimized(false);
	const auto geometry = toplevel_->base->geometry;
	auto* layoutOutput = wlr_output_layout_output_at(server_.outputLayout(),
		sceneTree_->node.x + geometry.width / 2.0,
		sceneTree_->node.y + geometry.height / 2.0);
	if (!layoutOutput) {
		layoutOutput = wlr_output_layout_get_center_output(server_.outputLayout());
	}
	const auto area = server_.placementArea(layoutOutput);
	if (maximized_ || configuredSnap_) {
		toplevel_->requested.maximized = false;
		snap_.reset();
		unpairSnap();
		configureLayout();
		if (pendingGeometry_) {
			pendingGeometry_->x =
				area.x + std::max(0, (area.width - pendingGeometry_->width) / 2);
			pendingGeometry_->y =
				area.y + std::max(0, (area.height - pendingGeometry_->height) / 2);
		}
	} else {
		setPosition(area.x + std::max(0, (area.width - geometry.width) / 2),
			area.y + std::max(0, (area.height - geometry.height) / 2));
	}
	focus(toplevel_->base->surface);
}

wlr_box XdgView::normalGeometry() const {
	if (restoreGeometry_) return *restoreGeometry_;
	// A client may have started maximized, without a previous normal size.
	const auto& geometry = toplevel_->base->geometry;
	auto* output = wlr_output_layout_output_at(server_.outputLayout(),
		sceneTree_->node.x + geometry.width / 2.0,
		sceneTree_->node.y + geometry.height / 2.0);
	const auto area = server_.placementArea(output);
	return {area.x, area.y, std::max(1, area.width * 2 / 3),
		std::max(1, area.height * 2 / 3)};
}

bool XdgView::restoring() const noexcept {
	return restoreAnimation_ && restoreAnimation_->active();
}

void XdgView::restoreForDrag(int x, int y) {
	if (!restoresOnDrag()) return;
	wlr_box from = toplevel_->base->geometry;
	from.x = sceneTree_->node.x;
	from.y = sceneTree_->node.y;
	wlr_box target = normalGeometry();
	target.x = x;
	target.y = y;
	restoreAnimation_.reset();
	restoreGeometry_ = target;
	restoreFromDrag_ = true;
	toplevel_->requested.maximized = false;
	// Moving a snapped window takes it out of its half and its partnership.
	snap_.reset();
	unpairSnap();
	// Notify the client before preparing the visual transition.
	keepGrab_ = true;
	configureLayout();
	keepGrab_ = false;
	restoreAnimation_ = WindowRestoreAnimation::create(server_, *this, from, target);
	moveForDrag(x, y);
}

void XdgView::moveForDrag(int x, int y) {
	setPosition(x, y);
	if (restoreFromDrag_ && pendingGeometry_) {
		// A delayed configure ACK must not move a continuing drag backwards.
		pendingGeometry_->x = sceneTree_->node.x;
		pendingGeometry_->y = sceneTree_->node.y;
	}
	if (restoring()) restoreAnimation_->moveTarget(sceneTree_->node.x, sceneTree_->node.y);
}

void XdgView::finishRestoreAnimation() {
	if (restoring() && restoreAnimation_->finished() && !pendingGeometry_) {
		restoreAnimation_->hide();
		wlr_scene_node_set_enabled(&sceneTree_->node, mapped_);
	}
}

wlr_output* XdgView::layoutOutput() const {
	// A configured layout names its output even before the client acks it.
	if (configuredArea_) {
		return wlr_output_layout_output_at(server_.outputLayout(),
			configuredArea_->x + configuredArea_->width / 2.0,
			configuredArea_->y + configuredArea_->height / 2.0);
	}
	const auto& geometry = toplevel_->base->geometry;
	return wlr_output_layout_output_at(server_.outputLayout(),
		sceneTree_->node.x + geometry.width / 2.0,
		sceneTree_->node.y + geometry.height / 2.0);
}

double XdgView::snapLeftFraction(SnapSide side) const noexcept {
	if (side == SnapSide::Left) return snapFraction_;
	if (snapPartner_ && snapPartner_->snap_ == SnapSide::Left) {
		return snapPartner_->snapFraction_;
	}
	return 1.0 - snapFraction_;
}

int XdgView::minimumWidth() const noexcept {
	return std::max(minimumSnapWidth, toplevel_->current.min_width);
}

XdgView* XdgView::findSnapPartner(wlr_output* output, SnapSide side) const {
	// The topmost window snapped to the other half of the same output.
	const SnapSide other = oppositeSide(side);
	for (View* candidate : server_.stackedViews()) {
		auto* view = dynamic_cast<XdgView*>(candidate);
		if (!view) continue;
		if (view == this || !view->mapped_ || view->minimized_) continue;
		if (view->configuredSnap_ == other && view->layoutOutput() == output) {
			return view;
		}
	}
	return nullptr;
}

wlr_box XdgView::snapArea(wlr_output* output, SnapSide side) const {
	wlr_box area = server_.placementArea(output);
	double leftFraction = 0.5;
	if (const XdgView* partner = findSnapPartner(output, side)) {
		const XdgView* left = side == SnapSide::Left ? this : partner;
		const XdgView* right = side == SnapSide::Right ? this : partner;
		const double partnerLeft = side == SnapSide::Left ?
			1.0 - partner->snapFraction_ : partner->snapFraction_;
		leftFraction = splitFractionAt(area.x, area.width,
			area.x + area.width * partnerLeft, left->minimumWidth(),
			right->minimumWidth());
	}
	const SnapSpan span = snapSpan(area.x, area.width, side, leftFraction);
	area.x = span.x;
	area.width = span.width;
	return area;
}

void XdgView::snap(wlr_output* output, SnapSide side) {
	if (!mapped_ || fullscreen_) return;
	XdgView* partner = findSnapPartner(output, side);
	unpairSnap();
	toplevel_->requested.maximized = false;
	snap_ = side;
	snapFraction_ = 0.5;
	if (partner) {
		// The partner keeps its width and this view takes the rest, unless
		// the rest is narrower than this view's minimum.
		partner->unpairSnap();
		partner->snapPartner_ = this;
		snapPartner_ = partner;
		const wlr_box area = server_.placementArea(output);
		const XdgView* left = side == SnapSide::Left ? this : partner;
		const XdgView* right = side == SnapSide::Right ? this : partner;
		// The partner holds the other side: its own share gives the split.
		const double partnerLeft = side == SnapSide::Left ?
			1.0 - partner->snapFraction_ : partner->snapFraction_;
		const double leftFraction = splitFractionAt(area.x, area.width,
			area.x + area.width * partnerLeft, left->minimumWidth(),
			right->minimumWidth());
		const double ownFraction =
			side == SnapSide::Left ? leftFraction : 1.0 - leftFraction;
		snapFraction_ = ownFraction;
		partner->snapFraction_ = 1.0 - ownFraction;
	}
	wlr_log(WLR_DEBUG, "Snapped toplevel %s to the %s half (share %.3f)%s",
		toplevel_->app_id ? toplevel_->app_id : "(no app id)",
		side == SnapSide::Left ? "left" : "right", snapFraction_,
		partner ? " next to a partner" : "");
	configureLayout(true, output);
	if (partner) partner->configureLayout(false, output);
}

void XdgView::resizeSnap(double edgeX) {
	if (!mapped_ || !configuredSnap_) return;
	wlr_output* output = layoutOutput();
	if (!output) return;
	const wlr_box area = server_.placementArea(output);
	const SnapSide side = *configuredSnap_;
	XdgView* partner = snapPartner_ && snapPartner_->configuredSnap_ ==
		oppositeSide(side) && snapPartner_->layoutOutput() == output ?
		snapPartner_ : nullptr;
	XdgView* left = side == SnapSide::Left ? this : partner;
	XdgView* right = side == SnapSide::Right ? this : partner;
	const double leftFraction = splitFractionAt(area.x, area.width, edgeX,
		left ? left->minimumWidth() : 0, right ? right->minimumWidth() : 0);
	if (left) left->snapFraction_ = leftFraction;
	if (right) right->snapFraction_ = 1.0 - leftFraction;
	keepGrab_ = true;
	configureLayout(false, output);
	keepGrab_ = false;
	if (partner) partner->configureLayout(false, output);
}

void XdgView::setTiledEdges(std::optional<SnapSide> side) {
	if (wl_resource_get_version(toplevel_->resource) < tiledStatesSinceVersion) {
		return;
	}
	// The inner edge stays untiled: clients drop their resize border on a
	// tiled edge, and that edge is how the two halves are resized.
	std::uint32_t edges = 0;
	if (side) {
		edges = WLR_EDGE_TOP | WLR_EDGE_BOTTOM |
			(*side == SnapSide::Left ? WLR_EDGE_LEFT : WLR_EDGE_RIGHT);
	}
	if (toplevel_->scheduled.tiled != edges) {
		wlr_xdg_toplevel_set_tiled(toplevel_, edges);
	}
}

void XdgView::anchorSnapped() {
	// While a shared edge is dragged, configures follow each other faster
	// than the client acks them, so the position of the configure the client
	// draws is often skipped (applyPosition waits for the newest one). A
	// snapped window's outer edge is fixed, so place it from that edge and
	// the size the client actually committed.
	if (!mapped_ || !configuredSnap_ || !configuredArea_ || restoring()) return;
	const auto& geometry = toplevel_->base->geometry;
	const int x = *configuredSnap_ == SnapSide::Left ? configuredArea_->x
		: configuredArea_->x + configuredArea_->width - geometry.width;
	if (sceneTree_->node.x != x || sceneTree_->node.y != configuredArea_->y) {
		setPosition(x, configuredArea_->y);
	}
}

void XdgView::unpairSnap() noexcept {
	if (!snapPartner_) return;
	if (snapPartner_->snapPartner_ == this) snapPartner_->snapPartner_ = nullptr;
	snapPartner_ = nullptr;
}

void XdgView::configureLayout(bool force, wlr_output* preferredOutput) {
	const bool maximized = toplevel_->requested.maximized;
	const bool fullscreen = toplevel_->requested.fullscreen;
	if ((maximized || fullscreen) && snap_) {
		// Maximize and fullscreen take the window out of its half for good:
		// leaving them returns it to its size from before it was snapped.
		snap_.reset();
		unpairSnap();
	}
	const std::optional<SnapSide> snap = snap_;
	const bool wasManaged = managedLayout();
	const bool managed = maximized || fullscreen || snap;
	if (managed && restoreAnimation_) {
		restoreAnimation_.reset();
		restoreFromDrag_ = false;
		wlr_scene_node_set_enabled(&sceneTree_->node, mapped_);
	}
	if (managed && !wasManaged && mapped_ && !restoreGeometry_) {
		restoreGeometry_ = toplevel_->base->geometry;
		restoreGeometry_->x = sceneTree_->node.x;
		restoreGeometry_->y = sceneTree_->node.y;
	}

	auto* output = preferredOutput ? preferredOutput : layoutOutput();
	if (fullscreen && toplevel_->requested.fullscreen_output) {
		output = toplevel_->requested.fullscreen_output;
	}
	if (!output) output = wlr_output_layout_get_center_output(server_.outputLayout());
	wlr_box area = server_.placementArea(output);
	const wlr_box bounds = area;
	if (fullscreen && output) {
		wlr_output_layout_get_box(server_.outputLayout(), output, &area);
	} else if (snap) {
		const SnapSpan span = snapSpan(area.x, area.width, *snap,
			snapLeftFraction(*snap));
		area.x = span.x;
		area.width = span.width;
	}
	const bool stateChanged = maximized_ != maximized ||
		fullscreen_ != fullscreen || configuredSnap_ != snap;
	if (!force && managed && !stateChanged && configuredArea_ &&
			configuredArea_->x == area.x && configuredArea_->y == area.y &&
			configuredArea_->width == area.width && configuredArea_->height == area.height) return;
	wlr_xdg_toplevel_set_bounds(toplevel_, bounds.width, bounds.height);
	maximized_ = maximized;
	fullscreen_ = fullscreen;
	configuredSnap_ = snap;
	wlr_xdg_toplevel_set_maximized(toplevel_, maximized);
	wlr_xdg_toplevel_set_fullscreen(toplevel_, fullscreen);
	setTiledEdges(snap);
	if (managed && area.width > 0 && area.height > 0) {
		if (!keepGrab_ && server_.cursor().grabbedView() == this) {
			server_.cursor().cancelInteractive();
		}
		configuredArea_ = area;
		pendingGeometry_ = area;
		layoutSerial_ = wlr_xdg_toplevel_set_size(toplevel_, area.width, area.height);
	} else if (!managed) {
		configuredArea_.reset();
		if (wasManaged && restoreGeometry_) {
			pendingGeometry_ = restoreGeometry_;
			layoutSerial_ = wlr_xdg_toplevel_set_size(toplevel_,
				restoreGeometry_->width, restoreGeometry_->height);
		} else {
			wlr_xdg_toplevel_set_size(toplevel_, 0, 0);
		}
	}
}

void XdgView::handleMap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XdgView>(listener);
	if (!view.maximized_ && !view.fullscreen_) {
		const wlr_box area = view.server_.placementArea();
		const wlr_box geometry = view.toplevel_->base->geometry;
		view.setPosition(
			area.x + std::max(0, (area.width - geometry.width) / 2),
			area.y + std::max(0, (area.height - geometry.height) / 2));
	} else {
		view.applyPosition();
	}
	view.mapped_ = true;
	view.foreign_ = ForeignToplevel::create(view.server_, view, view.server_.foreignToplevelManager());
	wlr_scene_node_set_enabled(&view.sceneTree_->node, true);
	view.focus(view.toplevel_->base->surface);
}

void XdgView::handleUnmap(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XdgView>(listener);
	view.foreign_.reset();
	view.mapped_ = false;
	view.restoreAnimation_.reset();
	view.restoreFromDrag_ = false;
	view.maximized_ = false;
	view.fullscreen_ = false;
	view.minimized_ = false;
	view.unpairSnap();
	view.snap_.reset();
	view.configuredSnap_.reset();
	view.snapFraction_ = 0.5;
	view.restoreGeometry_.reset();
	view.configuredArea_.reset();
	view.pendingGeometry_.reset();
	wlr_scene_node_set_enabled(&view.sceneTree_->node, false);
	if (view.server_.cursor().grabbedView() == &view) {
		view.server_.cursor().cancelInteractive();
	}
	if (view.server_.viewForSurface(view.server_.seat()->keyboard_state.focused_surface) == &view) {
		view.server_.focusNext(&view);
	}
}

void XdgView::handleCommit(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XdgView>(listener);
	view.applyPosition();
	view.anchorSnapped();
	if (view.restoring() && !view.pendingGeometry_ && !view.toplevel_->current.maximized) {
		view.restoreAnimation_->useRestoredContent();
	}
	if (view.mapped_) view.setPosition(view.sceneTree_->node.x, view.sceneTree_->node.y);
	if (view.foreign_) view.foreign_->update();
	if (!view.toplevel_->base->initial_commit) {
		return;
	}
	wlr_xdg_toplevel_set_wm_capabilities(view.toplevel_,
		WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MAXIMIZE |
		WLR_XDG_TOPLEVEL_WM_CAPABILITIES_FULLSCREEN);
	view.configureLayout();
}

void XdgView::handleDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XdgView>(listener);
	Server& server = view.server_;
	view.restoreAnimation_.reset();
	if (server.cursor().grabbedView() == &view) {
		server.cursor().cancelInteractive();
	}
	view.unpairSnap();
	// wlr_scene_xdg_surface owns and destroys its tree with the XDG surface.
	view.foreign_.reset();
	view.toplevel_->base->data = nullptr;
	view.sceneTree_ = nullptr;
	view.toplevel_ = nullptr;
	server.removeView(view);
}

void XdgView::handleRequestMove(wl_listener* listener, void* data) {
	auto& view = SignalListener::owner<XdgView>(listener);
	auto* event = static_cast<wlr_xdg_toplevel_move_event*>(data);
	beginRequestGrab(view.server_, view, event->seat, event->serial,
		CursorMode::Move, 0);
}

void XdgView::handleRequestResize(wl_listener* listener, void* data) {
	auto& view = SignalListener::owner<XdgView>(listener);
	auto* event = static_cast<wlr_xdg_toplevel_resize_event*>(data);
	beginRequestGrab(view.server_, view, event->seat, event->serial,
		CursorMode::Resize, event->edges);
}

void XdgView::handleRequestMaximize(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XdgView>(listener);
	wlr_log(WLR_DEBUG, "Client asked to %s toplevel %s",
		view.toplevel_->requested.maximized ? "maximize" : "unmaximize",
		view.toplevel_->app_id ? view.toplevel_->app_id : "(no app id)");
	if (view.toplevel_->base->initialized) view.configureLayout();
}

void XdgView::handleRequestFullscreen(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XdgView>(listener);
	if (view.toplevel_->base->initialized) view.configureLayout();
}

void XdgView::handleRequestMinimize(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<XdgView>(listener);
	if (view.mapped_) view.setMinimized(true);
}

void beginViewRequestGrab(Server& server, View& view, wlr_seat_client* seat,
	std::uint32_t serial, CursorMode mode, std::uint32_t edges) {
	// No seat client (Xwayland has not bound the seat yet) must not match
	// "no client has pointer focus".
	if (!seat) return;
	beginRequestGrab(server, view, seat, serial, mode, edges);
}

} // namespace pane
