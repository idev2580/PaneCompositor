// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/ShortcutKey.hpp"
#include "pane/ShortcutTable.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace pane {

class Server;

// Runs shortcut actions for key combinations reported by Keyboard and
// owns the key capture used by the settings app to read a new key
// (docs/design/Shortcuts.md). Every shortcut action runs from run() only,
// so a check that blocks shortcuts (for example while the session is
// locked) belongs there.
class Shortcuts final {
public:
	explicit Shortcuts(Server& server);

	Shortcuts(const Shortcuts&) = delete;
	Shortcuts& operator=(const Shortcuts&) = delete;

	// A key that is not a modifier was pressed. Returns true when the key
	// was used (by an action or by the capture) and must not reach clients.
	bool handleKeyPress(const ShortcutKey& key);
	// Modifier-only shortcuts ("Super", docs/design/Shortcuts.md D1) are
	// tracked here for the whole seat. A modifier key went down; `fresh`
	// is true when no other key was down, which starts a new combination.
	void handleModifierPress(std::uint32_t modifier, bool fresh);
	// A modifier key went up: runs the modifier-only combination once if
	// nothing cancelled it. Modifier keys always reach clients.
	void handleModifierRelease();
	// Any other input (a key that is not a modifier, a pointer button or
	// scroll, a touch) cancels the pending modifier-only combination.
	void cancelModifierOnly() noexcept { modifierOnlyArmed_ = false; }

	[[nodiscard]] const ShortcutTable& table() const noexcept {
		return table_;
	}
	ShortcutTable::Result setOverrides(const ShortcutTable::Overrides& overrides,
		std::string* detail);

	// While capturing, no action runs; the next combination is reported
	// through Server::emitShortcutCaptured and the capture ends. A
	// cancelled capture reports an empty string.
	bool startCapture();
	void cancelCapture();
	[[nodiscard]] bool capturing() const noexcept { return capturing_; }

private:
	bool run(const ShortcutKey& key);
	void finishCapture(const ShortcutKey& key);

	Server& server_;
	ShortcutTable table_;
	bool capturing_{};
	std::uint32_t modifierOnlyKeys_{};
	bool modifierOnlyArmed_{};
};

} // namespace pane
