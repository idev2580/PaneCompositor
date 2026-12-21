// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <memory>
#include <string>

struct sd_bus;
struct sd_bus_message;
struct sd_bus_error;
struct sd_bus_slot;
struct sd_bus_track;

namespace pane {

class Server;

// Shortcut adapter exposing org.pane.Compositor.Shortcuts at
// /org/pane/Compositor/Shortcuts. It shares the DisplayDbus connection
// like ShellDbus. The settings daemon is the only intended caller
// (docs/design/Shortcuts.md). Every call runs on the compositor thread.
class ShortcutDbus final {
public:
	static constexpr const char* objectPath = "/org/pane/Compositor/Shortcuts";
	static constexpr const char* interfaceName =
		"org.pane.Compositor.Shortcuts";

	// Attaches the object to an already-open bus. Returns nullptr when
	// the export fails.
	static std::unique_ptr<ShortcutDbus> attach(sd_bus* bus, Server& server);
	~ShortcutDbus();

	ShortcutDbus(const ShortcutDbus&) = delete;
	ShortcutDbus& operator=(const ShortcutDbus&) = delete;

	// Reports a captured key, or an empty string for a cancelled capture,
	// and stops watching the peer that started the capture.
	void emitCaptured(const std::string& key);
	void emitShortcutsChanged();

private:
	ShortcutDbus(sd_bus* bus, Server& server) noexcept;
	void releaseTrack();

	static int methodListActions(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodSetOverrides(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodStartCapture(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int methodCancelCapture(sd_bus_message* message, void* userdata,
		sd_bus_error* retError);
	static int handleCallerGone(sd_bus_track* track, void* userdata);

	Server& server_;
	sd_bus* bus_{};
	sd_bus_slot* slot_{};
	// Watches the peer that started the capture: when it leaves the bus,
	// the capture is cancelled so shortcuts never stay switched off.
	sd_bus_track* captureCaller_{};
};

} // namespace pane
