// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <memory>
#include <string>

#include <sys/types.h>

struct wl_event_source;

namespace pane {

class Server;

// Spawns and manages the user-selected Wayland virtual keyboard / input
// method desktop entry (X-KDE-Wayland-VirtualKeyboard=true), mirroring
// KWin's Virtual Keyboard lifecycle.
class InputMethodProcess final {
public:
	static std::unique_ptr<InputMethodProcess> create(Server& server);
	~InputMethodProcess();

	InputMethodProcess(const InputMethodProcess&) = delete;
	InputMethodProcess& operator=(const InputMethodProcess&) = delete;

	// Selects and launches the given .desktop file (or stops any active
	// input method when desktopPath is empty). Returns false if desktopPath
	// is non-empty and cannot be parsed or spawned.
	bool setDesktopFile(const std::string& desktopPath);
	[[nodiscard]] const std::string& desktopFile() const noexcept {
		return desktopPath_;
	}
	void stop() noexcept;

private:
	explicit InputMethodProcess(Server& server) noexcept;
	bool initialize();

	static int handleChildSignal(int signalNumber, void* data);

	Server& server_;
	wl_event_source* childSignalSource_{};
	std::string desktopPath_;
	pid_t processId_{-1};
	bool stopping_{false};
};

} // namespace pane
