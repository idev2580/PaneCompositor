// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"
#include "pane/SnapGesture.hpp"
#include "pane/Wlroots.hpp"
#include "pane/XwaylandTitleBar.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

struct wlr_cursor;
struct wlr_cursor_shape_manager_v1;
struct wlr_input_device;
struct wlr_output;
struct wlr_surface;
struct wlr_xcursor_manager;

namespace pane {

class Server;
class PointerGestures;
class MaximizePreview;
class View;
class XwaylandView;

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

	[[nodiscard]] wlr_cursor* handle() const noexcept { return cursor_; }

	void attach(wlr_input_device* device);
	// Loads xcursor assets for an output's scale factor (HiDPI support).
	void loadScale(float scale);
	// Maps one input device to an output (a null output clears the
	// mapping back to spanning the layout).
	void mapInputToOutput(wlr_input_device* device, wlr_output* output);
	// Starts a pointer-driven grab anchored at the cursor. Returns
	// false when the view state refuses the grab (fullscreen, or a
	// maximized resize).
	bool beginInteractive(View& view, CursorMode mode, std::uint32_t edges,
		std::uint32_t serial);
	// Starts a touch-driven grab anchored at the finger layout position
	// (the cursor is warped there first, so the shared grab math applies
	// unchanged) and remembers which seat touch point drives it.
	bool beginTouchInteractive(View& view, CursorMode mode,
		std::uint32_t edges, double lx, double ly, std::int32_t seatTouchId,
		std::uint32_t serial);
	// True when this exact request (same view, mode, edges, serial)
	// already drives the live grab: literal repeats must not re-anchor.
	[[nodiscard]] bool isActiveGrabFor(const View* view, CursorMode mode,
		std::uint32_t edges, std::uint32_t serial) const noexcept;
	// Advances a touch-driven grab to the finger position.
	void driveTouchGrab(double lx, double ly, std::uint32_t timeMsec);
	void finishTouchGrab();
	void cancelTouchGrab();
	[[nodiscard]] std::optional<std::int32_t> touchDriver() const noexcept {
		return touchDriver_;
	}
	void cancelInteractive() noexcept;
	// Rechecks the drag's snap target after reservations or outputs change.
	// Shows the default arrow, dropping any client cursor surface (used
	// when locking, so no app can draw over the lock screen).
	void resetImage();
	// Gives pointer focus to whatever is under the cursor now, without
	// waiting for the next motion.
	void refreshFocus();
	void refreshMaximizePreview();
	[[nodiscard]] View* grabbedView() const noexcept { return grabbedView_; }

	void absoluteToLayout(wlr_input_device* device, double x, double y,
		double& lx, double& ly) const;
	View* viewAt(double lx, double ly, wlr_surface*& surface,
		double& sx, double& sy) const;
	// The X11 window whose compositor-drawn title bar is at (lx, ly), and
	// which part of the bar is there; nullptr when there is none.
	XwaylandView* titleBarAt(double lx, double ly,
		XwaylandTitleBar::Part& part) const;
	// A finger went down on a title bar button; the button runs when the
	// same finger lifts over it.
	void pressTouchTitleBar(std::int32_t seatTouchId, XwaylandView& view,
		XwaylandTitleBar::Part part);
	// Ends a title bar touch press: runs the button when (lx, ly) is still
	// over it. False when the touch point did not press a title bar button.
	bool releaseTouchTitleBar(std::int32_t seatTouchId, double lx, double ly);
	void cancelTouchTitleBar(std::int32_t seatTouchId) noexcept;
	// Drops every pending title bar press on a window that goes away.
	void forgetTitleBarView(const XwaylandView* view) noexcept;

	// Programmatic pointer injection (used by EisInputBridge / RemoteInput).
	void injectMotion(double dx, double dy, std::uint32_t timeMsec);
	void injectMotionAbsolute(double lx, double ly, std::uint32_t timeMsec);
	void injectButton(std::uint32_t button, bool pressed,
		std::uint32_t timeMsec);
	void injectAxis(bool horizontal, double delta, std::int32_t discrete,
		std::uint32_t timeMsec);
	void injectFrame();

private:
	Cursor(Server& server) noexcept;
	bool initialize();
	void processMotion(std::uint32_t timeMsec);
	void updateMaximizePreview();
	[[nodiscard]] SnapTarget snapZone(wlr_output* output) const;
	void finishInteractive();
	// Points the seat at an open X11 menu when a press lands outside every
	// X11 window. True when it did.
	bool sendPressToXwaylandMenu();
	// True when a button event must not reach clients because the power
	// settings turned the screens off (the press, and that press's
	// release even after the screens are back on).
	bool dropButton(const wlr_pointer_button_event& event);
	static void handleMotion(wl_listener* listener, void* data);
	static void handleMotionAbsolute(wl_listener* listener, void* data);
	static void handleButton(wl_listener* listener, void* data);
	static void handleAxis(wl_listener* listener, void* data);
	static void handleFrame(wl_listener* listener, void* data);
	static void handleTouchFrame(wl_listener* listener, void* data);
	static void handleRequestSetCursor(wl_listener* listener, void* data);
	static void handleRequestSetShape(wl_listener* listener, void* data);

	Server& server_;
	wlr_cursor* cursor_{};
	std::unique_ptr<PointerGestures> gestures_;
	std::unique_ptr<MaximizePreview> maximizePreview_;
	SnapGesture snapGesture_;
	std::uint32_t lastPressedButton_{};
	std::uint32_t moveButton_{};
	std::vector<std::uint32_t> droppedButtons_;
	wlr_xcursor_manager* xcursorManager_{};
	wlr_cursor_shape_manager_v1* shapeManager_{};
	CursorMode mode_{CursorMode::Passthrough};
	View* grabbedView_{};
	std::optional<std::int32_t> touchDriver_;
	std::uint32_t lastRequestSerial_{};
	// Edges the client asked to resize; resizeEdges_ may be narrowed.
	std::uint32_t requestEdges_{};
	// The resize moves a snapped window's shared edge.
	bool resizingSnapped_{};
	double grabX_{};
	double grabY_{};
	double grabStartX_{};
	double grabStartY_{};
	bool restorePending_{};
	wlr_box grabGeometry_{};
	std::uint32_t resizeEdges_{};
	// A title bar button pressed with the pointer; it runs on release over
	// the same button.
	XwaylandView* pressedTitleBarView_{};
	XwaylandTitleBar::Part pressedTitleBarPart_{XwaylandTitleBar::Part::None};
	struct TitleBarPress {
		XwaylandView* view;
		XwaylandTitleBar::Part part;
	};
	std::map<std::int32_t, TitleBarPress> touchTitleBarPresses_;
	SignalListener motionListener_;
	SignalListener motionAbsoluteListener_;
	SignalListener buttonListener_;
	SignalListener axisListener_;
	SignalListener frameListener_;
	SignalListener touchFrameListener_;
	SignalListener requestSetCursorListener_;
	SignalListener requestSetShapeListener_;
};

} // namespace pane
