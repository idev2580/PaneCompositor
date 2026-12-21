// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <memory>

struct sd_bus;
struct sd_bus_message;
struct sd_bus_error;
struct sd_bus_slot;
struct wl_event_source;

namespace pane {

class Server;

// Session-bus adapter exposing org.pane.Compositor.Power at
// /org/pane/Compositor/Power (power button and lid actions, screen-off
// state). Like InputDbus it owns its own service name and is driven by
// the Wayland event loop, so every method runs on the compositor thread.
class PowerDbus final {
public:
	static constexpr const char* serviceName = "org.pane.Compositor.Power";
	static constexpr const char* objectPath = "/org/pane/Compositor/Power";
	static constexpr const char* interfaceName = "org.pane.Compositor.Power";

	// Returns nullptr when no session bus is available.
	static std::unique_ptr<PowerDbus> create(Server& server);
	~PowerDbus();

	PowerDbus(const PowerDbus&) = delete;
	PowerDbus& operator=(const PowerDbus&) = delete;

	void emitScreenOffChanged(bool off);

private:
	explicit PowerDbus(Server& server) noexcept;
	bool initialize();
	void dispatch();
	void rearm();
	void process();

	static int handleBusIo(int fd, std::uint32_t mask, void* data);
	static int handleBusTimer(void* data);
	static int methodGetPowerButtonAction(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodSetPowerButtonAction(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodGetLidCloseAction(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodSetLidCloseAction(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodGetScreenOff(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetScreenOff(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetScreenOffTimeout(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodSetScreenOffTimeout(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodGetAutoSuspendTimeout(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodSetAutoSuspendTimeout(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);

	Server& server_;
	sd_bus* bus_{};
	sd_bus_slot* slot_{};
	wl_event_source* ioSource_{};
	wl_event_source* timerSource_{};
};

} // namespace pane
