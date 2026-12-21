// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/WindowRestoreAnimation.hpp"

#include "pane/Server.hpp"
#include "pane/View.hpp"

extern "C" {
#include <wlr/types/wlr_buffer.h>
}

#include <algorithm>
#include <cmath>
#include <ctime>

namespace pane {
namespace {
constexpr double durationMsec = 180.0;
constexpr int frameMsec = 16;

void sendFrameDone(wlr_surface* surface, int, int, void* data) {
	wlr_surface_send_frame_done(surface, static_cast<const timespec*>(data));
}
}

WindowRestoreAnimation::WindowRestoreAnimation(View& view,
		const wlr_box& from, const wlr_box& target)
	: view_{view}, from_{from}, target_{target}, contentGeometry_{from} {}

std::unique_ptr<WindowRestoreAnimation> WindowRestoreAnimation::create(
		Server& server, View& view, const wlr_box& from, const wlr_box& target) {
	auto animation = std::unique_ptr<WindowRestoreAnimation>{
		new WindowRestoreAnimation{view, from, target}};
	return animation->initialize(server) ? std::move(animation) : nullptr;
}

bool WindowRestoreAnimation::initialize(Server& server) {
	tree_ = wlr_scene_tree_create(server.viewTree());
	if (!tree_) return false;
	wlr_scene_node_for_each_buffer(&view_.sceneTree()->node, captureBuffer, this);
	if (buffers_.empty() || captureFailed_) return false;
	timer_ = wl_event_loop_add_timer(server.eventLoop(), handleTimer, this);
	if (!timer_) return false;
	active_ = true;
	render(0.0);
	wlr_scene_node_set_enabled(&view_.sceneTree()->node, false);
	wl_event_source_timer_update(timer_, frameMsec);
	return true;
}

WindowRestoreAnimation::~WindowRestoreAnimation() {
	if (timer_) wl_event_source_remove(timer_);
	if (tree_) wlr_scene_node_destroy(&tree_->node);
}

void WindowRestoreAnimation::captureBuffer(wlr_scene_buffer* source,
		int x, int y, void* data) {
	auto& animation = *static_cast<WindowRestoreAnimation*>(data);
	if (!source->buffer) return;
	auto* clone = wlr_scene_buffer_create(animation.tree_, source->buffer);
	if (!clone) {
		animation.captureFailed_ = true;
		return;
	}
	wlr_scene_buffer_set_source_box(clone, &source->src_box);
	wlr_scene_buffer_set_transform(clone, source->transform);
	wlr_scene_buffer_set_opacity(clone, source->opacity);
	wlr_scene_buffer_set_filter_mode(clone, WLR_SCALE_FILTER_BILINEAR);
	int width = source->dst_width;
	int height = source->dst_height;
	if (width == 0 || height == 0) {
		width = source->buffer->width;
		height = source->buffer->height;
		if ((source->transform & 1) != 0) std::swap(width, height);
	}
	animation.buffers_.push_back({clone,
		{x - animation.contentGeometry_.x, y - animation.contentGeometry_.y, width, height}});
}

void WindowRestoreAnimation::useRestoredContent() {
	if (contentReady_ || !active_) return;
	// An ACK-only commit can precede the actual redraw: wait for a new buffer.
	if ((view_.surface()->current.committed & WLR_SURFACE_STATE_BUFFER) == 0) return;
	auto previousBuffers = std::move(buffers_);
	buffers_.clear();
	const auto previousGeometry = contentGeometry_;
	contentGeometry_ = view_.geometry();
	contentGeometry_.x = view_.sceneTree()->node.x;
	contentGeometry_.y = view_.sceneTree()->node.y;
	captureFailed_ = false;
	// The traversal skips disabled nodes. No frame is rendered during this swap.
	wlr_scene_node_set_enabled(&view_.sceneTree()->node, true);
	wlr_scene_node_for_each_buffer(&view_.sceneTree()->node, captureBuffer, this);
	wlr_scene_node_set_enabled(&view_.sceneTree()->node, false);
	if (buffers_.empty() || captureFailed_) {
		for (const auto& buffer : buffers_) wlr_scene_node_destroy(&buffer.node->node);
		buffers_ = std::move(previousBuffers);
		contentGeometry_ = previousGeometry;
		return;
	}
	for (const auto& buffer : previousBuffers) wlr_scene_node_destroy(&buffer.node->node);
	// Respect the geometry actually committed by the client, including size constraints.
	target_.width = contentGeometry_.width;
	target_.height = contentGeometry_.height;
	contentReady_ = true;
	started_ = std::chrono::steady_clock::now();
	render(0.0);
	wl_event_source_timer_update(timer_, frameMsec);
}

void WindowRestoreAnimation::moveTarget(int x, int y) {
	target_.x = x;
	target_.y = y;
	render(progress_);
}

void WindowRestoreAnimation::hide() {
	active_ = false;
	wl_event_source_timer_update(timer_, 0);
	wlr_scene_node_set_enabled(&tree_->node, false);
	// Release the retained buffers immediately after the live surface is ready.
	for (const auto& buffer : buffers_) wlr_scene_node_destroy(&buffer.node->node);
	buffers_.clear();
}

void WindowRestoreAnimation::render(double progress) {
	progress_ = progress;
	const double eased = 1.0 - std::pow(1.0 - progress, 3.0);
	const auto interpolate = [eased](int from, int to) {
		return static_cast<int>(std::lround(from + (to - from) * eased));
	};
	const int width = std::max(1, interpolate(from_.width, target_.width));
	const int height = std::max(1, interpolate(from_.height, target_.height));
	const double scaleX = static_cast<double>(width) / std::max(1, contentGeometry_.width);
	const double scaleY = static_cast<double>(height) / std::max(1, contentGeometry_.height);
	wlr_scene_node_set_position(&tree_->node,
		interpolate(from_.x, target_.x), interpolate(from_.y, target_.y));
	for (const auto& buffer : buffers_) {
		const auto& box = buffer.geometry;
		const int left = static_cast<int>(std::lround(box.x * scaleX));
		const int top = static_cast<int>(std::lround(box.y * scaleY));
		const int right = static_cast<int>(std::lround((box.x + box.width) * scaleX));
		const int bottom = static_cast<int>(std::lround((box.y + box.height) * scaleY));
		wlr_scene_node_set_position(&buffer.node->node, left, top);
		wlr_scene_buffer_set_dest_size(buffer.node,
			std::max(1, right - left), std::max(1, bottom - top));
	}
}

int WindowRestoreAnimation::handleTimer(void* data) {
	auto& animation = *static_cast<WindowRestoreAnimation*>(data);
	if (!animation.active_) return 0;
	if (animation.contentReady_) {
		const double elapsed = std::chrono::duration<double, std::milli>(
			std::chrono::steady_clock::now() - animation.started_).count();
		animation.render(std::clamp(elapsed / durationMsec, 0.0, 1.0));
	}
	// The live tree is hidden, so normal scene frame callbacks cannot reach it.
	// Keep clients rendering their restore configure, even if the ACK is late.
	timespec now{};
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_surface_for_each_surface(animation.view_.surface(),
		sendFrameDone, &now);
	if (animation.contentReady_ && animation.progress_ >= 1.0) {
		animation.finished_ = true;
		animation.view_.finishRestoreAnimation();
	}
	if (animation.active_) wl_event_source_timer_update(animation.timer_, frameMsec);
	return 0;
}

} // namespace pane
