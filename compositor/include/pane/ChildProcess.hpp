// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <string>

#include <sys/types.h>

struct wl_event_source;

namespace pane {

class Server;

// A compositor-owned child process: spawned when the compositor starts and
// reaped when it exits or when the compositor shuts down. Subclasses only
// provide the program identity (log label, environment override and the
// sibling binary name looked up next to the compositor executable).
class ChildProcess {
public:
	virtual ~ChildProcess();

	ChildProcess(const ChildProcess&) = delete;
	ChildProcess& operator=(const ChildProcess&) = delete;

	bool start();
	void stop() noexcept;
	[[nodiscard]] bool running() const noexcept { return processId_ > 0; }
	[[nodiscard]] pid_t processId() const noexcept { return processId_; }

protected:
	ChildProcess(Server& server, std::string label,
		std::string environmentOverride, std::string siblingName) noexcept;
	bool initialize();
	[[nodiscard]] std::string executable() const;

private:
	static int handleChildSignal(int signalNumber, void* data);

	Server& server_;
	std::string label_;
	std::string environmentOverride_;
	std::string siblingName_;
	wl_event_source* childSignalSource_{};
	pid_t processId_{-1};
	bool stopping_{false};
};

} // namespace pane
