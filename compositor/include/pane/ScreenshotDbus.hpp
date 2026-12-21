// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <filesystem>
#include <functional>
#include <memory>

struct sd_bus;
struct sd_bus_message;
struct sd_bus_error;
struct sd_bus_slot;

namespace pane {

class GrimCapture;
class Server;

// Screenshot adapter exposing org.pane.Compositor.Screenshot at
// /org/pane/Compositor/Screenshot. It shares the DisplayDbus connection:
// one service name, one more object path. TakeFullScreen saves every
// output to one PNG (see ScreenshotPath.hpp for the file name) and
// replies with the file path once grim finished, so the call is answered
// after the compositor event loop has served grim. One capture runs at a
// time; a call during a capture is refused. Keyboard shortcuts use
// the same capture path without a pending bus call.
class ScreenshotDbus final {
public:
	void takeScreenshot();
	static constexpr const char* objectPath =
		"/org/pane/Compositor/Screenshot";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Screenshot";

	// Attaches the object to an already-open bus. `replied` runs after a
	// reply sent outside the bus dispatch (the capture finishing), so the
	// bus owner can watch the bus fd for writing if the reply was queued.
	// Returns nullptr when the export fails; the caller keeps running
	// without this object.
	static std::unique_ptr<ScreenshotDbus> attach(
		sd_bus* bus, Server& server, std::function<void()> replied);
	~ScreenshotDbus();

	ScreenshotDbus(const ScreenshotDbus&) = delete;
	ScreenshotDbus& operator=(const ScreenshotDbus&) = delete;

private:
	ScreenshotDbus(Server& server, std::function<void()> replied) noexcept;

	static int methodTakeFullScreen(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	void finishCapture(bool saved);

	Server& server_;
	std::function<void()> replied_;
	sd_bus_slot* slot_{};
	// The running capture and the call waiting for its reply.
	std::unique_ptr<GrimCapture> capture_;
	sd_bus_message* pendingCall_{};
	std::filesystem::path pendingFile_;
};

} // namespace pane
