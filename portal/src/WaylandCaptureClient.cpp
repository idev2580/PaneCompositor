// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/WaylandCaptureClient.hpp"
#include "pane/portal/CaptureTransform.hpp"

#include "ext-foreign-toplevel-list-v1-client-protocol.h"
#include "ext-image-capture-source-v1-client-protocol.h"
#include "ext-image-copy-capture-v1-client-protocol.h"
#include "xdg-output-unstable-v1-client-protocol.h"

#include <QDebug>
#include <QSocketNotifier>
#include <QTimer>

#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

#include <cstring>
#include <vector>

namespace pane::portal {
namespace {

struct ShmBuffer {
	wl_buffer* buffer{};
	void* data{};
	std::size_t size{};
	std::uint32_t width{};
	std::uint32_t height{};
	std::uint32_t stride{};
	std::uint32_t format{};

	~ShmBuffer() { reset(); }

	void reset() {
		if (buffer) {
			wl_buffer_destroy(buffer);
			buffer = nullptr;
		}
		if (data && data != MAP_FAILED) {
			::munmap(data, size);
			data = nullptr;
		}
		size = 0;
		width = height = stride = format = 0;
	}

	bool allocate(wl_shm* shm, std::uint32_t w, std::uint32_t h,
		std::uint32_t fmt) {
		reset();
		if (!shm || w == 0U || h == 0U) {
			return false;
		}
		const std::uint32_t s = w * 4U;
		const std::size_t bytes = static_cast<std::size_t>(s) * h;
		const int fd = ::memfd_create("pane-portal-shm", MFD_CLOEXEC);
		if (fd < 0) {
			return false;
		}
		if (::ftruncate(fd, static_cast<off_t>(bytes)) < 0) {
			::close(fd);
			return false;
		}
		void* mapped =
			::mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		if (mapped == MAP_FAILED) {
			::close(fd);
			return false;
		}
		wl_shm_pool* pool =
			wl_shm_create_pool(shm, fd, static_cast<std::int32_t>(bytes));
		::close(fd);
		if (!pool) {
			::munmap(mapped, bytes);
			return false;
		}
		wl_buffer* buf = wl_shm_pool_create_buffer(pool, 0,
			static_cast<std::int32_t>(w), static_cast<std::int32_t>(h),
			static_cast<std::int32_t>(s), fmt);
		wl_shm_pool_destroy(pool);
		if (!buf) {
			::munmap(mapped, bytes);
			return false;
		}
		buffer = buf;
		data = mapped;
		size = bytes;
		width = w;
		height = h;
		stride = s;
		format = fmt;
		return true;
	}
};

} // namespace

struct WaylandCaptureClient::ActiveCapture {
	WaylandCaptureClient* owner{};
	std::uint64_t id{};
	bool oneShot{};
	bool firstFrame{true};
	std::uint32_t transform{WL_OUTPUT_TRANSFORM_NORMAL};
	ext_image_capture_source_v1* source{};
	ext_image_copy_capture_session_v1* session{};
	ext_image_copy_capture_frame_v1* frame{};
	ShmBuffer buffer;
	std::uint32_t pendingWidth{};
	std::uint32_t pendingHeight{};
	std::uint32_t chosenFormat{WL_SHM_FORMAT_ARGB8888};
	bool hasFormat{};
	bool stopped{};
	FrameCallback onFrame;
	StoppedCallback onStopped;

	~ActiveCapture() {
		if (frame) {
			ext_image_copy_capture_frame_v1_destroy(frame);
			frame = nullptr;
		}
		if (session) {
			ext_image_copy_capture_session_v1_destroy(session);
			session = nullptr;
		}
		if (source) {
			ext_image_capture_source_v1_destroy(source);
			source = nullptr;
		}
		buffer.reset();
	}

	void scheduleNextFrame() {
		if (stopped || !session || frame || !owner || !owner->shm_) {
			return;
		}
		if (pendingWidth == 0U || pendingHeight == 0U) {
			return;
		}
		if (!buffer.buffer || buffer.width != pendingWidth ||
				buffer.height != pendingHeight ||
				buffer.format != chosenFormat) {
			if (!buffer.allocate(owner->shm_, pendingWidth, pendingHeight,
					chosenFormat)) {
				return;
			}
		}
		frame = ext_image_copy_capture_session_v1_create_frame(session);
		if (!frame) {
			return;
		}
		static const ext_image_copy_capture_frame_v1_listener frameListener{
			.transform = [](void* data, ext_image_copy_capture_frame_v1*,
							 std::uint32_t value) {
				static_cast<ActiveCapture*>(data)->transform = value;
			},
			.damage = [](void*, ext_image_copy_capture_frame_v1*, std::int32_t,
						  std::int32_t, std::int32_t, std::int32_t) {},
			.presentation_time = [](void*, ext_image_copy_capture_frame_v1*,
									 std::uint32_t, std::uint32_t,
									 std::uint32_t) {},
			.ready = &ActiveCapture::onFrameReady,
			.failed = &ActiveCapture::onFrameFailed,
		};
		ext_image_copy_capture_frame_v1_add_listener(
			frame, &frameListener, this);
		ext_image_copy_capture_frame_v1_attach_buffer(frame, buffer.buffer);
		ext_image_copy_capture_frame_v1_damage_buffer(frame, 0, 0,
			static_cast<std::int32_t>(buffer.width),
			static_cast<std::int32_t>(buffer.height));
		ext_image_copy_capture_frame_v1_capture(frame);
		owner->flushDisplay();
	}

	static void onBufferSize(void* data, ext_image_copy_capture_session_v1*,
		std::uint32_t width, std::uint32_t height) {
		auto* self = static_cast<ActiveCapture*>(data);
		self->pendingWidth = width;
		self->pendingHeight = height;
	}

	static void onShmFormat(void* data, ext_image_copy_capture_session_v1*,
		std::uint32_t format) {
		auto* self = static_cast<ActiveCapture*>(data);
		if (format == WL_SHM_FORMAT_ARGB8888) {
			self->chosenFormat = format;
			self->hasFormat = true;
		} else if (!self->hasFormat && format == WL_SHM_FORMAT_XRGB8888) {
			self->chosenFormat = format;
			self->hasFormat = true;
		}
	}

	static void onDone(void* data, ext_image_copy_capture_session_v1*) {
		auto* self = static_cast<ActiveCapture*>(data);
		if (!self->frame) {
			self->scheduleNextFrame();
		}
	}

	static void onStoppedEvent(void* data, ext_image_copy_capture_session_v1*) {
		auto* self = static_cast<ActiveCapture*>(data);
		self->stopped = true;
		auto cb = self->onStopped;
		const std::uint64_t id = self->id;
		WaylandCaptureClient* owner = self->owner;
		QTimer::singleShot(0, owner, [owner, id, cb]() {
			owner->stopStream(id);
			if (cb) {
				cb();
			}
		});
	}

	static void onFrameReady(void* data, ext_image_copy_capture_frame_v1* f) {
		auto* self = static_cast<ActiveCapture*>(data);
		ext_image_copy_capture_frame_v1_destroy(f);
		if (self->frame == f) {
			self->frame = nullptr;
		}
		if (self->onFrame && self->buffer.data) {
			const bool hasAlpha =
				self->buffer.format == WL_SHM_FORMAT_ARGB8888;
			const auto& buffer = self->buffer;
			const auto* pixels = static_cast<const std::uint8_t*>(buffer.data);
			if (self->firstFrame) {
				qInfo() << "First capture frame" << self->id << buffer.width
						<< buffer.height << "transform" << self->transform;
				self->firstFrame = false;
			}
			if (self->transform == WL_OUTPUT_TRANSFORM_NORMAL) {
				self->onFrame(pixels, buffer.width, buffer.height, buffer.stride, hasAlpha);
			} else {
				const QImage raw(pixels, buffer.width, buffer.height, buffer.stride,
					hasAlpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
				const QImage oriented = orientCapture(raw, self->transform);
				self->onFrame(oriented.constBits(), oriented.width(), oriented.height(),
					static_cast<std::uint32_t>(oriented.bytesPerLine()), hasAlpha);
			}
		}
		if (self->oneShot) {
			const std::uint64_t id = self->id;
			WaylandCaptureClient* owner = self->owner;
			QTimer::singleShot(0, owner, [owner, id]() { owner->stopStream(id); });
		} else if (!self->stopped) {
			self->scheduleNextFrame();
		}
	}

	static void onFrameFailed(void* data, ext_image_copy_capture_frame_v1* f,
		std::uint32_t reason) {
		auto* self = static_cast<ActiveCapture*>(data);
		ext_image_copy_capture_frame_v1_destroy(f);
		if (self->frame == f) {
			self->frame = nullptr;
		}
		qWarning() << "Capture frame failed" << self->id << "reason" << reason;
		if (reason ==
			EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_BUFFER_CONSTRAINTS) {
			self->buffer.reset();
			if (!self->stopped) {
				self->scheduleNextFrame();
			}
			return;
		}
		if (reason == EXT_IMAGE_COPY_CAPTURE_FRAME_V1_FAILURE_REASON_STOPPED ||
				self->oneShot) {
			self->stopped = true;
			auto cb = self->onStopped;
			const std::uint64_t id = self->id;
			WaylandCaptureClient* owner = self->owner;
			QTimer::singleShot(0, owner, [owner, id, cb]() {
				owner->stopStream(id);
				if (cb) {
					cb();
				}
			});
		}
	}
};

WaylandCaptureClient::WaylandCaptureClient(QObject* parent) : QObject{parent} {}

WaylandCaptureClient::~WaylandCaptureClient() {
	captures_.clear();
	if (notifier_) {
		notifier_->setEnabled(false);
		delete notifier_;
		notifier_ = nullptr;
	}
	for (auto& [handle, desc] : toplevels_) {
		static_cast<void>(desc);
		ext_foreign_toplevel_handle_v1_destroy(handle);
	}
	toplevels_.clear();
	for (auto& [name, desc] : outputs_) {
		static_cast<void>(name);
		if (desc->xdgOutput) {
			zxdg_output_v1_destroy(desc->xdgOutput);
		}
		if (desc->output) {
			wl_output_destroy(desc->output);
		}
	}
	outputs_.clear();
	if (toplevelSourceManager_) {
		ext_foreign_toplevel_image_capture_source_manager_v1_destroy(
			toplevelSourceManager_);
	}
	if (outputSourceManager_) {
		ext_output_image_capture_source_manager_v1_destroy(
			outputSourceManager_);
	}
	if (captureManager_) {
		ext_image_copy_capture_manager_v1_destroy(captureManager_);
	}
	if (toplevelList_) {
		ext_foreign_toplevel_list_v1_destroy(toplevelList_);
	}
	if (xdgOutputManager_) {
		zxdg_output_manager_v1_destroy(xdgOutputManager_);
	}
	if (shm_) {
		wl_shm_destroy(shm_);
	}
	if (registry_) {
		wl_registry_destroy(registry_);
	}
	if (display_) {
		wl_display_disconnect(display_);
		display_ = nullptr;
	}
}

bool WaylandCaptureClient::connectToCompositor() {
	if (display_) {
		return true;
	}
	display_ = wl_display_connect(nullptr);
	if (!display_) {
		qWarning() << "WaylandCaptureClient: wl_display_connect failed";
		return false;
	}
	registry_ = wl_display_get_registry(display_);
	static const wl_registry_listener registryListener{
		.global = &WaylandCaptureClient::onGlobal,
		.global_remove = &WaylandCaptureClient::onGlobalRemove,
	};
	wl_registry_add_listener(registry_, &registryListener, this);
	wl_display_roundtrip(display_);
	wl_display_roundtrip(display_);

	const int fd = wl_display_get_fd(display_);
	notifier_ = new QSocketNotifier{fd, QSocketNotifier::Read, this};
	connect(notifier_, &QSocketNotifier::activated, this,
		&WaylandCaptureClient::dispatchEvents);
	qInfo() << "WaylandCaptureClient connected:" << outputs_.size()
			<< "output(s)," << toplevels_.size() << "toplevel(s)";
	return true;
}

void WaylandCaptureClient::dispatchEvents() {
	if (!display_) {
		return;
	}
	if (wl_display_dispatch(display_) < 0) {
		qWarning() << "WaylandCaptureClient: Wayland display disconnected";
		if (notifier_) {
			notifier_->setEnabled(false);
		}
		return;
	}
	flushDisplay();
}

void WaylandCaptureClient::flushDisplay() {
	if (display_) {
		wl_display_flush(display_);
	}
}

QList<OutputDescriptor> WaylandCaptureClient::outputs() const {
	QList<OutputDescriptor> list;
	for (const auto& [name, desc] : outputs_) {
		static_cast<void>(name);
		list.append(*desc);
	}
	return list;
}

QList<ToplevelDescriptor> WaylandCaptureClient::toplevels() const {
	QList<ToplevelDescriptor> list;
	for (const auto& [handle, desc] : toplevels_) {
		static_cast<void>(handle);
		list.append(*desc);
	}
	return list;
}

OutputDescriptor* WaylandCaptureClient::findOutput(const QString& name) {
	if (outputs_.empty()) {
		return nullptr;
	}
	if (name.isEmpty()) {
		return outputs_.begin()->second.get();
	}
	for (auto& [globalName, desc] : outputs_) {
		static_cast<void>(globalName);
		if (desc->name == name) {
			return desc.get();
		}
	}
	return nullptr;
}

ToplevelDescriptor* WaylandCaptureClient::findToplevel(const QString& target) {
	for (auto& [handle, desc] : toplevels_) {
		static_cast<void>(handle);
		if (desc->identifier == target) {
			return desc.get();
		}
	}
	for (auto& [handle, desc] : toplevels_) {
		static_cast<void>(handle);
		if (!target.isEmpty() && desc->appId == target) {
			return desc.get();
		}
	}
	return nullptr;
}

std::uint64_t WaylandCaptureClient::startStream(const QString& sourceKind,
	const QString& target, bool paintCursors, FrameCallback onFrame,
	StoppedCallback onStopped) {
	if (!display_ || !captureManager_ || !shm_) {
		return 0U;
	}
	ext_image_capture_source_v1* source = nullptr;
	if (sourceKind == QStringLiteral("window")) {
		if (!toplevelSourceManager_) {
			return 0U;
		}
		ToplevelDescriptor* top = findToplevel(target);
		if (!top || !top->handle) {
			return 0U;
		}
		source = ext_foreign_toplevel_image_capture_source_manager_v1_create_source(
			toplevelSourceManager_, top->handle);
	} else {
		if (!outputSourceManager_) {
			return 0U;
		}
		OutputDescriptor* out = findOutput(target);
		if (!out || !out->output) {
			return 0U;
		}
		source = ext_output_image_capture_source_manager_v1_create_source(
			outputSourceManager_, out->output);
	}
	if (!source) {
		return 0U;
	}
	const std::uint32_t options = paintCursors
		? static_cast<std::uint32_t>(
			  EXT_IMAGE_COPY_CAPTURE_MANAGER_V1_OPTIONS_PAINT_CURSORS)
		: 0U;
	ext_image_copy_capture_session_v1* session =
		ext_image_copy_capture_manager_v1_create_session(
			captureManager_, source, options);
	if (!session) {
		ext_image_capture_source_v1_destroy(source);
		return 0U;
	}

	auto capture = std::make_unique<ActiveCapture>();
	capture->owner = this;
	capture->id = nextStreamId_++;
	capture->source = source;
	capture->session = session;
	capture->onFrame = std::move(onFrame);
	capture->onStopped = std::move(onStopped);

	static const ext_image_copy_capture_session_v1_listener sessionListener{
		.buffer_size = &ActiveCapture::onBufferSize,
		.shm_format = &ActiveCapture::onShmFormat,
		.dmabuf_device = [](void*, ext_image_copy_capture_session_v1*,
							 wl_array*) {},
		.dmabuf_format = [](void*, ext_image_copy_capture_session_v1*,
							 std::uint32_t, wl_array*) {},
		.done = &ActiveCapture::onDone,
		.stopped = &ActiveCapture::onStoppedEvent,
	};
	ext_image_copy_capture_session_v1_add_listener(
		session, &sessionListener, capture.get());

	const std::uint64_t id = capture->id;
	captures_.emplace(id, std::move(capture));
	flushDisplay();
	return id;
}

void WaylandCaptureClient::stopStream(std::uint64_t streamId) {
	captures_.erase(streamId);
	flushDisplay();
}

bool WaylandCaptureClient::captureOnce(const QString& sourceKind,
	const QString& target, bool paintCursors, ScreenshotCallback onDone) {
	auto finished = std::make_shared<bool>(false);
	const std::uint64_t id = startStream(
		sourceKind, target, paintCursors,
		[finished, onDone](const std::uint8_t* pixels, std::uint32_t width,
			std::uint32_t height, std::uint32_t stride, bool hasAlpha) {
			if (*finished) {
				return;
			}
			*finished = true;
			const QImage::Format fmt =
				hasAlpha ? QImage::Format_ARGB32 : QImage::Format_RGB32;
			QImage image(static_cast<int>(width), static_cast<int>(height), fmt);
			for (std::uint32_t row = 0; row < height; ++row) {
				std::memcpy(image.scanLine(static_cast<int>(row)),
					pixels + row * stride,
					static_cast<std::size_t>(std::min(
						stride, static_cast<std::uint32_t>(image.bytesPerLine()))));
			}
			if (onDone) {
				onDone(image);
			}
		},
		[finished, onDone]() {
			if (*finished) {
				return;
			}
			*finished = true;
			if (onDone) {
				onDone(QImage{});
			}
		});
	if (id == 0U) {
		return false;
	}
	if (const auto it = captures_.find(id); it != captures_.end()) {
		it->second->oneShot = true;
	}
	// A powered-down output may never deliver a frame or a failure event.
	QTimer::singleShot(5000, this, [this, id, finished, onDone]() {
		if (*finished) return;
		*finished = true;
		qWarning() << "Screenshot timed out waiting for frame" << id;
		stopStream(id);
		if (onDone) onDone(QImage{});
	});
	return true;
}

void WaylandCaptureClient::bindXdgOutput(OutputDescriptor& out) {
	if (!xdgOutputManager_ || !out.output || out.xdgOutput) {
		return;
	}
	out.xdgOutput =
		zxdg_output_manager_v1_get_xdg_output(xdgOutputManager_, out.output);
	static const zxdg_output_v1_listener listener{
		.logical_position = [](void* data, zxdg_output_v1*, std::int32_t x,
								std::int32_t y) {
			auto* d = static_cast<OutputDescriptor*>(data);
			d->x = x;
			d->y = y;
		},
		.logical_size = [](void* data, zxdg_output_v1*, std::int32_t w,
							std::int32_t h) {
			auto* d = static_cast<OutputDescriptor*>(data);
			d->width = w;
			d->height = h;
		},
		.done = [](void*, zxdg_output_v1*) {},
		.name = [](void* data, zxdg_output_v1*, const char* name) {
			auto* d = static_cast<OutputDescriptor*>(data);
			d->name = QString::fromUtf8(name ? name : "");
		},
		.description = [](void*, zxdg_output_v1*, const char*) {},
	};
	zxdg_output_v1_add_listener(out.xdgOutput, &listener, &out);
}

void WaylandCaptureClient::onGlobal(void* data, wl_registry* registry,
	std::uint32_t name, const char* interface, std::uint32_t version) {
	auto* self = static_cast<WaylandCaptureClient*>(data);
	const std::string_view iface{interface};
	if (iface == wl_shm_interface.name) {
		self->shm_ = static_cast<wl_shm*>(
			wl_registry_bind(registry, name, &wl_shm_interface, 1));
	} else if (iface == wl_output_interface.name) {
		auto desc = std::make_unique<OutputDescriptor>();
		desc->globalName = name;
		desc->output = static_cast<wl_output*>(wl_registry_bind(
			registry, name, &wl_output_interface, std::min(version, 4U)));
		OutputDescriptor* raw = desc.get();
		self->outputs_.emplace(name, std::move(desc));
		self->bindXdgOutput(*raw);
		Q_EMIT self->outputsChanged();
	} else if (iface == zxdg_output_manager_v1_interface.name) {
		self->xdgOutputManager_ = static_cast<zxdg_output_manager_v1*>(
			wl_registry_bind(registry, name, &zxdg_output_manager_v1_interface,
				std::min(version, 3U)));
		for (auto& [outName, desc] : self->outputs_) {
			static_cast<void>(outName);
			self->bindXdgOutput(*desc);
		}
	} else if (iface == ext_foreign_toplevel_list_v1_interface.name) {
		self->toplevelList_ = static_cast<ext_foreign_toplevel_list_v1*>(
			wl_registry_bind(
				registry, name, &ext_foreign_toplevel_list_v1_interface, 1));
		static const ext_foreign_toplevel_list_v1_listener listListener{
			.toplevel = &WaylandCaptureClient::onToplevel,
			.finished = &WaylandCaptureClient::onToplevelFinished,
		};
		ext_foreign_toplevel_list_v1_add_listener(
			self->toplevelList_, &listListener, self);
	} else if (iface == ext_image_copy_capture_manager_v1_interface.name) {
		self->captureManager_ = static_cast<ext_image_copy_capture_manager_v1*>(
			wl_registry_bind(registry, name,
				&ext_image_copy_capture_manager_v1_interface, 1));
	} else if (iface ==
			ext_output_image_capture_source_manager_v1_interface.name) {
		self->outputSourceManager_ =
			static_cast<ext_output_image_capture_source_manager_v1*>(
				wl_registry_bind(registry, name,
					&ext_output_image_capture_source_manager_v1_interface, 1));
	} else if (iface ==
			ext_foreign_toplevel_image_capture_source_manager_v1_interface
				.name) {
		self->toplevelSourceManager_ =
			static_cast<ext_foreign_toplevel_image_capture_source_manager_v1*>(
				wl_registry_bind(registry, name,
					&ext_foreign_toplevel_image_capture_source_manager_v1_interface,
					1));
	}
}

void WaylandCaptureClient::onGlobalRemove(
	void* data, wl_registry*, std::uint32_t name) {
	auto* self = static_cast<WaylandCaptureClient*>(data);
	if (auto it = self->outputs_.find(name); it != self->outputs_.end()) {
		if (it->second->xdgOutput) {
			zxdg_output_v1_destroy(it->second->xdgOutput);
		}
		if (it->second->output) {
			wl_output_destroy(it->second->output);
		}
		self->outputs_.erase(it);
		Q_EMIT self->outputsChanged();
	}
}

void WaylandCaptureClient::onToplevel(void* data,
	ext_foreign_toplevel_list_v1*, ext_foreign_toplevel_handle_v1* handle) {
	auto* self = static_cast<WaylandCaptureClient*>(data);
	auto desc = std::make_unique<ToplevelDescriptor>();
	desc->handle = handle;
	ToplevelDescriptor* raw = desc.get();
	self->toplevels_.emplace(handle, std::move(desc));

	static const ext_foreign_toplevel_handle_v1_listener handleListener{
		.closed = [](void* user, ext_foreign_toplevel_handle_v1* h) {
			auto* client = static_cast<WaylandCaptureClient*>(user);
			client->toplevels_.erase(h);
			ext_foreign_toplevel_handle_v1_destroy(h);
			Q_EMIT client->toplevelsChanged();
		},
		.done = [](void* user, ext_foreign_toplevel_handle_v1*) {
			auto* client = static_cast<WaylandCaptureClient*>(user);
			Q_EMIT client->toplevelsChanged();
		},
		.title = [](void* user, ext_foreign_toplevel_handle_v1* h,
					 const char* title) {
			auto* client = static_cast<WaylandCaptureClient*>(user);
			if (const auto it = client->toplevels_.find(h);
					it != client->toplevels_.end()) {
				it->second->title = QString::fromUtf8(title ? title : "");
			}
		},
		.app_id = [](void* user, ext_foreign_toplevel_handle_v1* h,
					  const char* appId) {
			auto* client = static_cast<WaylandCaptureClient*>(user);
			if (const auto it = client->toplevels_.find(h);
					it != client->toplevels_.end()) {
				it->second->appId = QString::fromUtf8(appId ? appId : "");
			}
		},
		.identifier = [](void* user, ext_foreign_toplevel_handle_v1* h,
						  const char* identifier) {
			auto* client = static_cast<WaylandCaptureClient*>(user);
			if (const auto it = client->toplevels_.find(h);
					it != client->toplevels_.end()) {
				it->second->identifier =
					QString::fromUtf8(identifier ? identifier : "");
			}
		},
	};
	static_cast<void>(raw);
	ext_foreign_toplevel_handle_v1_add_listener(handle, &handleListener, self);
}

void WaylandCaptureClient::onToplevelFinished(
	void*, ext_foreign_toplevel_list_v1*) {}

} // namespace pane::portal
