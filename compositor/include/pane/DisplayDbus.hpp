// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <cstdint>
#include <memory>
#include <string>

struct sd_bus;
struct sd_bus_message;
struct sd_bus_error;
struct sd_bus_slot;
struct wl_event_source;

namespace pane {

class Server;
class RemoteInputDbus;
class ScreenshotDbus;
class SessionDbus;
class ShellDbus;
class ShortcutDbus;
class WindowsDbus;

// Session-bus adapter exposing org.pane.Compositor.Display. The sd-bus file
// descriptor and timeout are driven by the Wayland event loop, so every
// method runs on the compositor thread and may call wlroots directly.
class DisplayDbus final {
public:
	void takeScreenshot();
	static constexpr const char* serviceName = "org.pane.Compositor";
	static constexpr const char* objectPath = "/org/pane/Compositor/Display";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Display";

	// Returns nullptr when no session bus is available; the compositor
	// keeps running without D-Bus in that case.
	static std::unique_ptr<DisplayDbus> create(Server& server);
	~DisplayDbus();

	DisplayDbus(const DisplayDbus&) = delete;
	DisplayDbus& operator=(const DisplayDbus&) = delete;

	void emitOutputsChanged();
	void emitOutputChanged(const std::string& name);
	void emitTouchDevicesChanged();
	void emitToggleLauncher();
	void emitXwaylandScaleAppsChanged();
	void emitShortcutCaptured(const std::string& key);
	void emitShortcutsChanged();
	void emitLockedChanged(bool locked);
	void emitWindowsChanged();

private:
	explicit DisplayDbus(Server& server) noexcept;
	bool initialize();
	void dispatch();
	void rearm();
	void process();

	static int handleBusIo(int fd, std::uint32_t mask, void* data);
	static int handleBusTimer(void* data);
	static int methodGetOutputs(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetOutput(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetModes(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodApplyOutput(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetPrimary(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetPrimary(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetTouchDevices(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetOutputTouch(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetOutputTouch(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodGetXwaylandScaleApps(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);
	static int methodSetXwaylandScaleApps(sd_bus_message* message,
		void* userdata, sd_bus_error* retError);

	Server& server_;
	sd_bus* bus_{};
	sd_bus_slot* slot_{};
	wl_event_source* ioSource_{};
	wl_event_source* timerSource_{};
	std::unique_ptr<ShellDbus> shellDbus_;
	std::unique_ptr<SessionDbus> sessionDbus_;
	std::unique_ptr<WindowsDbus> windowsDbus_;
	std::unique_ptr<ShortcutDbus> shortcutDbus_;
	std::unique_ptr<ScreenshotDbus> screenshotDbus_;
	std::unique_ptr<RemoteInputDbus> remoteInputDbus_;
};

} // namespace pane
