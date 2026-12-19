#pragma once

#include "pane/ShortcutKey.hpp"
#include "pane/ShortcutTable.hpp"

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
	// Modifier keys were released with no other key pressed since the
	// first of them went down. Modifier keys always reach clients.
	void handleModifierRelease(const ShortcutKey& key);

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
};

} // namespace pane
