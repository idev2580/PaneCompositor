// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QImage>
#include <QList>
#include <QObject>
#include <QString>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>

class QSocketNotifier;

struct wl_display;
struct wl_output;
struct wl_registry;
struct wl_shm;
struct zxdg_output_manager_v1;
struct zxdg_output_v1;
struct ext_foreign_toplevel_list_v1;
struct ext_foreign_toplevel_handle_v1;
struct ext_image_copy_capture_manager_v1;
struct ext_output_image_capture_source_manager_v1;
struct ext_foreign_toplevel_image_capture_source_manager_v1;

namespace pane::portal {

struct OutputDescriptor {
	std::uint32_t globalName{};
	QString name;
	int x{};
	int y{};
	int width{};
	int height{};
	wl_output* output{};
	zxdg_output_v1* xdgOutput{};
};

struct ToplevelDescriptor {
	QString identifier;
	QString title;
	QString appId;
	ext_foreign_toplevel_handle_v1* handle{};
};

// Wayland client for ext-image-copy-capture-v1, ext-image-capture-source-v1,
// and ext-foreign-toplevel-list-v1. Drives both one-shot screenshots and
// continuous monitor/window capture streams for PipeWire.
class WaylandCaptureClient final : public QObject {
	Q_OBJECT

public:
	using FrameCallback = std::function<void(const std::uint8_t* pixels,
		std::uint32_t width, std::uint32_t height, std::uint32_t stride,
		bool hasAlpha)>;
	using StoppedCallback = std::function<void()>;
	using ScreenshotCallback = std::function<void(const QImage& image)>;

	explicit WaylandCaptureClient(QObject* parent = nullptr);
	~WaylandCaptureClient() override;

	bool connectToCompositor();
	[[nodiscard]] bool connected() const noexcept { return display_ != nullptr; }

	[[nodiscard]] QList<OutputDescriptor> outputs() const;
	[[nodiscard]] QList<ToplevelDescriptor> toplevels() const;

	// Starts continuous capture of an output (sourceKind="monitor",
	// target=output name) or window (sourceKind="window", target=toplevel
	// identifier or app_id). Returns stream handle ID (> 0) or 0 on error.
	std::uint64_t startStream(const QString& sourceKind, const QString& target,
		bool paintCursors, FrameCallback onFrame, StoppedCallback onStopped);
	void stopStream(std::uint64_t streamId);

	// Captures a single frame as QImage for ScreenshotPortal.
	bool captureOnce(const QString& sourceKind, const QString& target,
		bool paintCursors, ScreenshotCallback onDone);

Q_SIGNALS:
	void outputsChanged();
	void toplevelsChanged();

private Q_SLOTS:
	void dispatchEvents();

private:
	struct ActiveCapture;

	OutputDescriptor* findOutput(const QString& name);
	ToplevelDescriptor* findToplevel(const QString& target);
	void bindXdgOutput(OutputDescriptor& out);
	void flushDisplay();

	static void onGlobal(void* data, wl_registry* registry, std::uint32_t name,
		const char* interface, std::uint32_t version);
	static void onGlobalRemove(
		void* data, wl_registry* registry, std::uint32_t name);
	static void onToplevel(void* data, ext_foreign_toplevel_list_v1* list,
		ext_foreign_toplevel_handle_v1* handle);
	static void onToplevelFinished(
		void* data, ext_foreign_toplevel_list_v1* list);

	wl_display* display_{};
	wl_registry* registry_{};
	QSocketNotifier* notifier_{};
	wl_shm* shm_{};
	zxdg_output_manager_v1* xdgOutputManager_{};
	ext_foreign_toplevel_list_v1* toplevelList_{};
	ext_image_copy_capture_manager_v1* captureManager_{};
	ext_output_image_capture_source_manager_v1* outputSourceManager_{};
	ext_foreign_toplevel_image_capture_source_manager_v1*
		toplevelSourceManager_{};

	std::map<std::uint32_t, std::unique_ptr<OutputDescriptor>> outputs_;
	std::map<ext_foreign_toplevel_handle_v1*,
		std::unique_ptr<ToplevelDescriptor>>
		toplevels_;
	std::uint64_t nextStreamId_{1};
	std::map<std::uint64_t, std::unique_ptr<ActiveCapture>> captures_;
};

} // namespace pane::portal
