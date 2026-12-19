#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>

#include <sys/types.h>

struct wl_event_loop;
struct wl_event_source;

namespace pane {

// One run of grim(1), the wlroots screenshot tool, saving every output in
// its layout position to one PNG file. grim talks to this compositor
// through the screencopy protocol, so the compositor event loop must keep
// running while it works: the exit is watched with a pidfd (pidfd_open(2))
// on the event loop instead of waiting. The pidfd also keeps this child
// out of the SIGCHLD handlers of the other compositor children.
class GrimCapture final {
public:
	// Called once when grim exits; `saved` is true when it exited with
	// status 0. The capture object may be destroyed inside the call.
	using Finished = std::function<void(bool saved)>;

	// Starts grim writing to `file`. Returns nullptr when it could not be
	// started (grim missing, no pidfd support).
	static std::unique_ptr<GrimCapture> start(wl_event_loop* eventLoop,
		const std::filesystem::path& file, Finished finished);
	// Kills a grim still running and reaps it.
	~GrimCapture();

	GrimCapture(const GrimCapture&) = delete;
	GrimCapture& operator=(const GrimCapture&) = delete;

private:
	GrimCapture(pid_t processId, int processFd, Finished finished) noexcept;

	static int handleProcessExit(int fd, std::uint32_t mask, void* data);

	pid_t processId_{-1};
	int processFd_{-1};
	wl_event_source* exitSource_{};
	Finished finished_;
};

} // namespace pane
