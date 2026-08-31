#pragma once

#include <memory>
#include <string>

#include <sys/types.h>

struct wl_event_source;

namespace pane {

class Server;

class ShellProcess final {
public:
	static std::unique_ptr<ShellProcess> create(Server& server);
	~ShellProcess();

	ShellProcess(const ShellProcess&) = delete;
	ShellProcess& operator=(const ShellProcess&) = delete;

	bool start();
	void stop() noexcept;

private:
	explicit ShellProcess(Server& server) noexcept;
	bool initialize();
	[[nodiscard]] static std::string executable();
	static int handleChildSignal(int signalNumber, void* data);

	Server& server_;
	wl_event_source* childSignalSource_{};
	pid_t processId_{-1};
};

} // namespace pane
