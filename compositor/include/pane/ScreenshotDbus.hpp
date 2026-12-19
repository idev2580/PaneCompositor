#pragma once

#include <filesystem>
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
// time; a call during a capture is refused. Keyboard shortcuts are wired
// to this method later (requirement 16).
class ScreenshotDbus final {
public:
	static constexpr const char* objectPath =
		"/org/pane/Compositor/Screenshot";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Screenshot";

	// Attaches the object to an already-open bus. Returns nullptr when
	// the export fails; the caller keeps running without this object.
	static std::unique_ptr<ScreenshotDbus> attach(
		sd_bus* bus, Server& server);
	~ScreenshotDbus();

	ScreenshotDbus(const ScreenshotDbus&) = delete;
	ScreenshotDbus& operator=(const ScreenshotDbus&) = delete;

private:
	explicit ScreenshotDbus(Server& server) noexcept;

	static int methodTakeFullScreen(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	void finishCapture(bool saved);

	Server& server_;
	sd_bus_slot* slot_{};
	// The running capture and the call waiting for its reply.
	std::unique_ptr<GrimCapture> capture_;
	sd_bus_message* pendingCall_{};
	std::filesystem::path pendingFile_;
};

} // namespace pane
