// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/View.hpp"
#include "pane/Server.hpp"
#include "pane/Wlroots.hpp"

#include <atomic>

namespace pane {
namespace {

std::atomic<std::uint64_t> nextViewId{1};

} // namespace

View::View() noexcept
	: id_{nextViewId.fetch_add(1, std::memory_order_relaxed)},
	  captureSourceDestroyListener_{this, &View::handleCaptureSourceDestroy} {}

View::~View() {
	resetCaptureSource();
	unpairSnap();
}

wlr_box View::logicalBounds() const noexcept {
	const wlr_box size = geometry();
	const wlr_scene_tree* tree = sceneTree();
	return {tree ? tree->node.x : 0, tree ? tree->node.y : 0, size.width,
		size.height};
}

void View::notifyBoundsChanged(Server& server) {
	if (!mapped()) return;
	const auto box = logicalBounds();
	if (box.x == reportedBounds_.x && box.y == reportedBounds_.y &&
			box.width == reportedBounds_.width && box.height == reportedBounds_.height) {
		return;
	}
	reportedBounds_ = box;
	server.emitWindowsChanged();
}

std::string View::outputName() const {
	wlr_output* output = layoutOutput();
	return (output && output->name) ? std::string{output->name} : std::string{};
}

wlr_ext_image_capture_source_v1* View::ensureCaptureSource(
	wl_event_loop* eventLoop, wlr_allocator* allocator,
	wlr_renderer* renderer) {
	if (captureSource_) {
		return captureSource_;
	}
	wlr_scene_tree* tree = sceneTree();
	if (!tree || !eventLoop || !allocator || !renderer) {
		return nullptr;
	}
	captureSource_ = wlr_ext_image_capture_source_v1_create_with_scene_node(
		&tree->node, eventLoop, allocator, renderer);
	if (captureSource_) {
		captureSourceDestroyListener_.connect(captureSource_->events.destroy);
	}
	return captureSource_;
}

void View::resetCaptureSource() noexcept {
	captureSourceDestroyListener_.disconnect();
	captureSource_ = nullptr;
}

void View::handleCaptureSourceDestroy(wl_listener* listener, void* data) {
	static_cast<void>(data);
	auto& view = SignalListener::owner<View>(listener);
	view.captureSourceDestroyListener_.disconnect();
	view.captureSource_ = nullptr;
}

double View::snapLeftFraction(SnapSide side) const noexcept {
	if (side == SnapSide::Left) return snapFraction_;
	if (snapPartner_ && snapPartner_->snap_ == SnapSide::Left) {
		return snapPartner_->snapFraction_;
	}
	return 1.0 - snapFraction_;
}

View* View::findSnapPartner(wlr_output* output, SnapSide side) const {
	// The topmost window snapped to the other half of the same output.
	const SnapSide other = oppositeSide(side);
	for (View* view : snapServer().stackedViews()) {
		if (view == this || !view->mapped() || view->minimized()) continue;
		if (view->configuredSnap_ == other && view->layoutOutput() == output) {
			return view;
		}
	}
	return nullptr;
}

wlr_box View::snapArea(wlr_output* output, SnapSide side) const {
	wlr_box area = snapServer().placementArea(output);
	double leftFraction = 0.5;
	if (const View* partner = findSnapPartner(output, side)) {
		const View* left = side == SnapSide::Left ? this : partner;
		const View* right = side == SnapSide::Right ? this : partner;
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

void View::snap(wlr_output* output, SnapSide side) {
	if (!mapped() || fullscreenScheduled()) return;
	View* partner = findSnapPartner(output, side);
	unpairSnap();
	prepareSnap();
	snap_ = side;
	snapFraction_ = 0.5;
	if (partner) {
		// The partner keeps its width and this view takes the rest, unless
		// the rest is narrower than this view's minimum.
		partner->unpairSnap();
		partner->snapPartner_ = this;
		snapPartner_ = partner;
		const wlr_box area = snapServer().placementArea(output);
		const View* left = side == SnapSide::Left ? this : partner;
		const View* right = side == SnapSide::Right ? this : partner;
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
	applySnap(true, output);
	if (partner) partner->applySnap(false, output);
}

void View::resizeSnap(double edgeX) {
	if (!mapped() || !configuredSnap_) return;
	wlr_output* output = layoutOutput();
	if (!output) return;
	const wlr_box area = snapServer().placementArea(output);
	const SnapSide side = *configuredSnap_;
	View* partner = snapPartner_ && snapPartner_->configuredSnap_ ==
		oppositeSide(side) && snapPartner_->layoutOutput() == output ?
		snapPartner_ : nullptr;
	View* left = side == SnapSide::Left ? this : partner;
	View* right = side == SnapSide::Right ? this : partner;
	const double leftFraction = splitFractionAt(area.x, area.width, edgeX,
		left ? left->minimumWidth() : 0, right ? right->minimumWidth() : 0);
	if (left) left->snapFraction_ = leftFraction;
	if (right) right->snapFraction_ = 1.0 - leftFraction;
	keepGrab_ = true;
	applySnap(false, output);
	keepGrab_ = false;
	if (partner) partner->applySnap(false, output);
}

void View::unpairSnap() noexcept {
	if (!snapPartner_) return;
	if (snapPartner_->snapPartner_ == this) snapPartner_->snapPartner_ = nullptr;
	snapPartner_ = nullptr;
}

} // namespace pane
