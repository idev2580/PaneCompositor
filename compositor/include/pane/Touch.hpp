// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/SignalListener.hpp"

#include <cstdint>
#include <map>
#include <memory>

struct wlr_input_device;

namespace pane {

class Server;

// One touchscreen's seat state. Listens to the cursor-level touch signals
// (filtered by device) instead of the raw device signals, so coordinates
// arrive pre-rotated by the mapped output's transform — wlroots applies the
// rotation when re-emitting touch events for mapped devices.
class Touch final {
public:
	static std::unique_ptr<Touch> create(Server& server, wlr_input_device* device);
	// One logical device per remote session. Coordinates already use the
	// output layout, so there is no physical device or cursor listener.
	static std::unique_ptr<Touch> createRemote(Server& server);
	void down(std::int32_t id, double lx, double ly, std::uint32_t timeMs);
	void motion(std::int32_t id, double lx, double ly, std::uint32_t timeMs);
	void up(std::int32_t id, std::uint32_t timeMs);
	void cancel(std::int32_t id);
	~Touch();
	Touch(const Touch&) = delete;
	Touch& operator=(const Touch&) = delete;

	[[nodiscard]] wlr_input_device* device() const noexcept {
		return device_;
	}
	// Cancels every contact of this device for its clients and forgets
	// it, so later motion/up events of those contacts are dropped.
	void cancelAll();

private:
	Touch(Server& server, wlr_input_device* device) noexcept;
	void cancelPoints();
	void cancelTitleBarPoints() noexcept;
	bool beginTitleBarPoint(std::int32_t touchId, double lx, double ly,
		std::uint32_t timeMs);
	[[nodiscard]] bool isOwnEvent(const void* touch) const noexcept;
	static void handleDown(wl_listener* listener, void* data);
	static void handleMotion(wl_listener* listener, void* data);
	static void handleUp(wl_listener* listener, void* data);
	static void handleCancel(wl_listener* listener, void* data);
	static void handleDestroy(wl_listener* listener, void* data);

	Server& server_;
	wlr_input_device* device_;
	// Device-local IDs are translated to IDs unique across the seat.
	std::map<std::int32_t, std::int32_t> points_;
	// Contacts on a compositor-drawn X11 title bar: no client sees them.
	// Touch up carries no position, so the last one is kept for the
	// release test of title bar buttons.
	struct TitleBarPoint {
		std::int32_t seatId;
		double lx;
		double ly;
	};
	std::map<std::int32_t, TitleBarPoint> titleBarPoints_;
	SignalListener downListener_;
	SignalListener motionListener_;
	SignalListener upListener_;
	SignalListener cancelListener_;
	SignalListener destroyListener_;
};

} // namespace pane
