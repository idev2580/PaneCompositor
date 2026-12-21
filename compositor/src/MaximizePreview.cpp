// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/MaximizePreview.hpp"

#include "pane/MainColor.hpp"
#include "pane/Server.hpp"

#include <algorithm>
#include <cmath>

namespace pane {
namespace {
constexpr double durationMsec = 180.0;
constexpr int frameMsec = 16;
constexpr int borderWidth = 2;
}

MaximizePreview::MaximizePreview(Server& server) noexcept : server_{server} {}

std::unique_ptr<MaximizePreview> MaximizePreview::create(Server& server) {
	auto preview = std::unique_ptr<MaximizePreview>{new MaximizePreview{server}};
	return preview->initialize() ? std::move(preview) : nullptr;
}

bool MaximizePreview::initialize() {
	// Above application windows, below the shell's TopBar and overlay panels.
	tree_ = wlr_scene_tree_create(server_.viewTree());
	if (!tree_) return false;
	wlr_scene_node_set_enabled(&tree_->node, false);
	const PreviewColors colors = previewColors(server_.mainColor(), server_.colorScheme());
	fill_ = wlr_scene_rect_create(tree_, 1, 1, colors.fill.data());
	if (!fill_) return false;
	for (auto& border : borders_) {
		border = wlr_scene_rect_create(tree_, 1, 1, colors.border.data());
		if (!border) return false;
	}
	timer_ = wl_event_loop_add_timer(server_.eventLoop(), &MaximizePreview::handleTimer, this);
	return timer_ != nullptr;
}

MaximizePreview::~MaximizePreview() {
	if (timer_) wl_event_source_remove(timer_);
	if (tree_) wlr_scene_node_destroy(&tree_->node);
}

void MaximizePreview::show(const wlr_box& from, const wlr_box& target) {
	if (visible_ && target_.x == target.x && target_.y == target.y &&
			target_.width == target.width && target_.height == target.height) return;
	from_ = from;
	target_ = target;
	started_ = std::chrono::steady_clock::now();
	visible_ = true;
	// The colours can change between drags (colour scheme setting).
	const PreviewColors colors = previewColors(server_.mainColor(), server_.colorScheme());
	wlr_scene_rect_set_color(fill_, colors.fill.data());
	for (auto* border : borders_) wlr_scene_rect_set_color(border, colors.border.data());
	wlr_scene_node_raise_to_top(&tree_->node);
	wlr_scene_node_set_enabled(&tree_->node, true);
	render(0.0);
	wl_event_source_timer_update(timer_, frameMsec);
}

void MaximizePreview::hide() noexcept {
	visible_ = false;
	wl_event_source_timer_update(timer_, 0);
	wlr_scene_node_set_enabled(&tree_->node, false);
}

void MaximizePreview::render(double progress) {
	// Ease out: the window-shaped outline grows quickly and settles gently.
	const double eased = 1.0 - std::pow(1.0 - progress, 3.0);
	const auto interpolate = [eased](int from, int to) {
		return static_cast<int>(std::lround(from + (to - from) * eased));
	};
	const int x = interpolate(from_.x, target_.x);
	const int y = interpolate(from_.y, target_.y);
	const int width = std::max(1, interpolate(from_.width, target_.width));
	const int height = std::max(1, interpolate(from_.height, target_.height));
	wlr_scene_node_set_position(&tree_->node, x, y);
	wlr_scene_rect_set_size(fill_, width, height);
	const int horizontal = std::min(borderWidth, height);
	const int vertical = std::min(borderWidth, width);
	const std::array<wlr_box, 4> edges{{
		{0, 0, width, horizontal}, {0, height - horizontal, width, horizontal},
		{0, 0, vertical, height}, {width - vertical, 0, vertical, height}}};
	for (std::size_t i = 0; i < borders_.size(); ++i) {
		wlr_scene_node_set_position(&borders_[i]->node, edges[i].x, edges[i].y);
		wlr_scene_rect_set_size(borders_[i], edges[i].width, edges[i].height);
	}
}

int MaximizePreview::handleTimer(void* data) {
	auto& preview = *static_cast<MaximizePreview*>(data);
	if (!preview.visible_) return 0;
	const double elapsed = std::chrono::duration<double, std::milli>(
		std::chrono::steady_clock::now() - preview.started_).count();
	const double progress = std::clamp(elapsed / durationMsec, 0.0, 1.0);
	preview.render(progress);
	if (progress < 1.0) wl_event_source_timer_update(preview.timer_, frameMsec);
	return 0;
}

} // namespace pane
