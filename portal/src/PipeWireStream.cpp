// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/PipeWireStream.hpp"

#include "pane/portal/PipeWireContext.hpp"

#include <QDebug>

#include <algorithm>
#include <cstring>

#include <pipewire/pipewire.h>
#include <spa/buffer/buffer.h>
#include <spa/param/param.h>
#include <spa/param/video/format-utils.h>
#include <spa/pod/builder.h>

namespace pane::portal {
namespace {

const spa_pod* buildVideoFormatPod(spa_pod_builder* builder,
	std::uint32_t width, std::uint32_t height, bool hasAlpha) {
	const std::uint32_t fmt =
		hasAlpha ? SPA_VIDEO_FORMAT_BGRA : SPA_VIDEO_FORMAT_BGRx;
	const std::uint32_t altFmt =
		hasAlpha ? SPA_VIDEO_FORMAT_BGRx : SPA_VIDEO_FORMAT_BGRA;
	spa_pod_frame objFrame{};
	spa_pod_builder_push_object(
		builder, &objFrame, SPA_TYPE_OBJECT_Format, SPA_PARAM_EnumFormat);
	spa_pod_builder_prop(builder, SPA_FORMAT_mediaType, 0);
	spa_pod_builder_id(builder, SPA_MEDIA_TYPE_video);
	spa_pod_builder_prop(builder, SPA_FORMAT_mediaSubtype, 0);
	spa_pod_builder_id(builder, SPA_MEDIA_SUBTYPE_raw);

	spa_pod_builder_prop(builder, SPA_FORMAT_VIDEO_format, 0);
	spa_pod_frame fmtChoice{};
	spa_pod_builder_push_choice(builder, &fmtChoice, SPA_CHOICE_Enum, 0);
	spa_pod_builder_id(builder, fmt);
	spa_pod_builder_id(builder, fmt);
	spa_pod_builder_id(builder, altFmt);
	spa_pod_builder_pop(builder, &fmtChoice);

	const spa_rectangle size{std::max(1U, width), std::max(1U, height)};
	spa_pod_builder_prop(builder, SPA_FORMAT_VIDEO_size, 0);
	spa_pod_builder_rectangle(builder, size.width, size.height);

	spa_pod_builder_prop(builder, SPA_FORMAT_VIDEO_framerate, 0);
	spa_pod_frame fpsChoice{};
	spa_pod_builder_push_choice(builder, &fpsChoice, SPA_CHOICE_Range, 0);
	spa_pod_builder_fraction(builder, 60, 1);
	spa_pod_builder_fraction(builder, 0, 1);
	spa_pod_builder_fraction(builder, 144, 1);
	spa_pod_builder_pop(builder, &fpsChoice);

	return static_cast<const spa_pod*>(spa_pod_builder_pop(builder, &objFrame));
}

const spa_pod* buildBuffersPod(spa_pod_builder* builder, std::uint32_t width,
	std::uint32_t height) {
	const std::uint32_t stride = std::max(1U, width) * 4U;
	const std::uint32_t size = stride * std::max(1U, height);
	spa_pod_frame objFrame{};
	spa_pod_builder_push_object(
		builder, &objFrame, SPA_TYPE_OBJECT_ParamBuffers, SPA_PARAM_Buffers);

	spa_pod_builder_prop(builder, SPA_PARAM_BUFFERS_buffers, 0);
	spa_pod_frame countChoice{};
	spa_pod_builder_push_choice(builder, &countChoice, SPA_CHOICE_Range, 0);
	spa_pod_builder_int(builder, 4);
	spa_pod_builder_int(builder, 2);
	spa_pod_builder_int(builder, 8);
	spa_pod_builder_pop(builder, &countChoice);

	spa_pod_builder_prop(builder, SPA_PARAM_BUFFERS_blocks, 0);
	spa_pod_builder_int(builder, 1);

	spa_pod_builder_prop(builder, SPA_PARAM_BUFFERS_size, 0);
	spa_pod_builder_int(builder, static_cast<std::int32_t>(size));

	spa_pod_builder_prop(builder, SPA_PARAM_BUFFERS_stride, 0);
	spa_pod_builder_int(builder, static_cast<std::int32_t>(stride));

	spa_pod_builder_prop(builder, SPA_PARAM_BUFFERS_dataType, 0);
	spa_pod_builder_int(builder, (1 << SPA_DATA_MemFd));

	return static_cast<const spa_pod*>(spa_pod_builder_pop(builder, &objFrame));
}

} // namespace

PipeWireStream::PipeWireStream(PipeWireContext& context, std::uint32_t width,
	std::uint32_t height, bool hasAlpha) noexcept
	: context_{context},
	  width_{std::max(1U, width)},
	  height_{std::max(1U, height)},
	  hasAlpha_{hasAlpha} {}

std::unique_ptr<PipeWireStream> PipeWireStream::create(
	PipeWireContext& context, const std::string& label, std::uint32_t width,
	std::uint32_t height, bool hasAlpha) {
	if (!context.available()) {
		return nullptr;
	}
	auto stream = std::unique_ptr<PipeWireStream>{
		new PipeWireStream{context, width, height, hasAlpha}};
	return stream->initialize(label) ? std::move(stream) : nullptr;
}

bool PipeWireStream::initialize(const std::string& label) {
	static const pw_stream_events events = [] {
		pw_stream_events ev{};
		ev.version = PW_VERSION_STREAM_EVENTS;
		ev.state_changed = [](void* data, pw_stream_state oldState,
							   pw_stream_state newState, const char* error) {
			PipeWireStream::onStateChanged(data, static_cast<int>(oldState),
				static_cast<int>(newState), error);
		};
		ev.param_changed = &PipeWireStream::onParamChanged;
		ev.process = [](void* data) {
			auto& self = *static_cast<PipeWireStream*>(data);
			if (!self.pendingFrame_.empty() && self.streaming_ &&
					self.queueFrameLocked(self.pendingFrame_.data(), self.pendingStride_)) {
				self.pendingFrame_.clear();
			}
		};
		return ev;
	}();

	pw_thread_loop* loop = context_.threadLoop();
	pw_thread_loop_lock(loop);

	pw_properties* props = pw_properties_new(
		PW_KEY_MEDIA_TYPE, "Video",
		PW_KEY_MEDIA_CATEGORY, "Capture",
		PW_KEY_MEDIA_ROLE, "Screen",
		PW_KEY_NODE_NAME, label.c_str(),
		nullptr);
	stream_ = pw_stream_new(context_.core(), label.c_str(), props);
	if (!stream_) {
		pw_thread_loop_unlock(loop);
		return false;
	}
	pw_stream_add_listener(stream_, &listener_, &events, this);

	std::uint8_t podBuf[1024]{};
	spa_pod_builder builder{};
	spa_pod_builder_init(&builder, podBuf, sizeof(podBuf));
	const spa_pod* params[1] = {
		buildVideoFormatPod(&builder, width_, height_, hasAlpha_),
	};

	const int flags = PW_STREAM_FLAG_DRIVER | PW_STREAM_FLAG_MAP_BUFFERS;
	const int rc = pw_stream_connect(stream_, PW_DIRECTION_OUTPUT, PW_ID_ANY,
		static_cast<pw_stream_flags>(flags), params, 1);
	if (rc < 0) {
		qWarning() << "PipeWire: pw_stream_connect failed:" << rc;
		spa_hook_remove(&listener_);
		pw_stream_destroy(stream_);
		stream_ = nullptr;
		pw_thread_loop_unlock(loop);
		return false;
	}

	// Wait up to 2 seconds for PipeWire to assign a node ID.
	timespec abstime{};
	pw_thread_loop_get_time(loop, &abstime, 2 * SPA_NSEC_PER_SEC);
	while (nodeId_ == 0U && stream_) {
		const std::uint32_t id = pw_stream_get_node_id(stream_);
		if (id != PW_ID_ANY && id != 0U) {
			nodeId_ = id;
			break;
		}
		if (pw_thread_loop_timed_wait_full(loop, &abstime) != 0) {
			break;
		}
	}
	if (nodeId_ == 0U && stream_) {
		const std::uint32_t id = pw_stream_get_node_id(stream_);
		if (id != PW_ID_ANY) {
			nodeId_ = id;
		}
	}
	pw_thread_loop_unlock(loop);
	return nodeId_ != 0U;
}

PipeWireStream::~PipeWireStream() {
	if (stream_ && context_.threadLoop()) {
		pw_thread_loop* loop = context_.threadLoop();
		pw_thread_loop_lock(loop);
		spa_hook_remove(&listener_);
		pw_stream_destroy(stream_);
		stream_ = nullptr;
		pw_thread_loop_unlock(loop);
	}
}

void PipeWireStream::updateFormatParamsLocked() {
	if (!stream_) {
		return;
	}
	std::uint8_t podBuf[1024]{};
	spa_pod_builder builder{};
	spa_pod_builder_init(&builder, podBuf, sizeof(podBuf));
	const spa_pod* params[1] = {
		buildVideoFormatPod(&builder, width_, height_, hasAlpha_),
	};
	pw_stream_update_params(stream_, params, 1);
}

void PipeWireStream::pushFrame(const std::uint8_t* pixels, std::uint32_t width,
	std::uint32_t height, std::uint32_t stride, bool hasAlpha) {
	if (!pixels || !stream_ || !context_.threadLoop() || width == 0U ||
			height == 0U) {
		return;
	}
	pw_thread_loop* loop = context_.threadLoop();
	pw_thread_loop_lock(loop);
	const bool changed = width != width_ || height != height_ || hasAlpha != hasAlpha_;
	if (changed) {
		width_ = width;
		height_ = height;
		hasAlpha_ = hasAlpha;
		updateFormatParamsLocked();
	}
	// Capture can finish before the consumer attaches. A static desktop
	// may not produce another frame until the next damage event.
	if (changed || !streaming_ || !queueFrameLocked(pixels, stride)) {
		pendingStride_ = stride;
		pendingFrame_.assign(pixels, pixels + static_cast<std::size_t>(height) * stride);
	} else {
		pendingFrame_.clear();
	}
	if (streaming_) pw_stream_trigger_process(stream_);
	pw_thread_loop_unlock(loop);
}

bool PipeWireStream::queueFrameLocked(const std::uint8_t* pixels, std::uint32_t stride) {
	pw_buffer* pwBuf = pw_stream_dequeue_buffer(stream_);
	if (!pwBuf) return false;
	if (!pwBuf->buffer || pwBuf->buffer->n_datas == 0U) {
		pw_stream_return_buffer(stream_, pwBuf);
		return false;
	}
	spa_data& dst = pwBuf->buffer->datas[0];
	const std::uint32_t dstStride = width_ * 4U;
	const std::size_t size = static_cast<std::size_t>(dstStride) * height_;
	if (!dst.data || !dst.chunk || dst.maxsize < size || stride < dstStride) {
		pw_stream_return_buffer(stream_, pwBuf);
		return false;
	}
	auto* out = static_cast<std::uint8_t*>(dst.data);
	for (std::uint32_t row = 0; row < height_; ++row) {
		std::memcpy(out + row * dstStride, pixels + row * stride, dstStride);
	}
	dst.chunk->offset = 0;
	dst.chunk->stride = static_cast<std::int32_t>(dstStride);
	dst.chunk->size = static_cast<std::uint32_t>(size);
	return pw_stream_queue_buffer(stream_, pwBuf) >= 0;
}

void PipeWireStream::onStateChanged(
	void* data, int oldState, int newState, const char* error) {
	static_cast<void>(oldState);
	auto* self = static_cast<PipeWireStream*>(data);
	const auto state = static_cast<pw_stream_state>(newState);
	if (state == PW_STREAM_STATE_ERROR && error) {
		qWarning() << "PipeWire stream error:" << error;
	}
	self->streaming_ = (state == PW_STREAM_STATE_STREAMING);
	if (self->stream_) {
		if (self->streaming_ && !self->pendingFrame_.empty()) {
			pw_stream_trigger_process(self->stream_);
		}
		const std::uint32_t id = pw_stream_get_node_id(self->stream_);
		if (id != PW_ID_ANY && id != 0U) {
			self->nodeId_ = id;
		}
	}
	pw_thread_loop_signal(self->context_.threadLoop(), false);
}

void PipeWireStream::onParamChanged(
	void* data, std::uint32_t id, const spa_pod* param) {
	auto* self = static_cast<PipeWireStream*>(data);
	if (!param || id != SPA_PARAM_Format || !self->stream_) {
		return;
	}
	std::uint8_t podBuf[512]{};
	spa_pod_builder builder{};
	spa_pod_builder_init(&builder, podBuf, sizeof(podBuf));
	const spa_pod* params[1] = {
		buildBuffersPod(&builder, self->width_, self->height_),
	};
	pw_stream_update_params(self->stream_, params, 1);
}

} // namespace pane::portal
