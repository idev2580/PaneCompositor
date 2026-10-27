#pragma once

#include "pane/SignalListener.hpp"
#include "pane/Wlroots.hpp"

#include <cstdint>
#include <memory>
#include <utility>

struct wlr_cursor;
struct wlr_input_device;
struct wlr_surface;
struct wlr_xcursor_manager;

namespace pane {

class Server;
class View;

enum class CursorMode {
	Passthrough,
	Move,
	Resize,
};

class Cursor final {
public:
	static std::unique_ptr<Cursor> create(Server& server);
	~Cursor();

	Cursor(const Cursor&) = delete;
	Cursor& operator=(const Cursor&) = delete;

	void attach(wlr_input_device* device);
	void beginInteractive(View& view, CursorMode mode, std::uint32_t edges);
	void cancelInteractive() noexcept;
	[[nodiscard]] View* grabbedView() const noexcept { return grabbedView_; }
	[[nodiscard]] std::pair<double, double> position() const noexcept {
		return {cursor_->x, cursor_->y};
	}

private:
	Cursor(Server& server) noexcept;
	bool initialize();
	void processMotion(std::uint32_t timeMsec);
	View* viewAt(double lx, double ly, wlr_surface*& surface,
		double& sx, double& sy) const;

	static void handleMotion(wl_listener* listener, void* data);
	static void handleMotionAbsolute(wl_listener* listener, void* data);
	static void handleButton(wl_listener* listener, void* data);
	static void handleAxis(wl_listener* listener, void* data);
	static void handleFrame(wl_listener* listener, void* data);
	static void handleRequestSetCursor(wl_listener* listener, void* data);

	Server& server_;
	wlr_cursor* cursor_{};
	wlr_xcursor_manager* xcursorManager_{};
	CursorMode mode_{CursorMode::Passthrough};
	View* grabbedView_{};
	double grabX_{};
	double grabY_{};
	wlr_box grabGeometry_{};
	std::uint32_t resizeEdges_{};
	SignalListener motionListener_;
	SignalListener motionAbsoluteListener_;
	SignalListener buttonListener_;
	SignalListener axisListener_;
	SignalListener frameListener_;
	SignalListener requestSetCursorListener_;
};

} // namespace pane
