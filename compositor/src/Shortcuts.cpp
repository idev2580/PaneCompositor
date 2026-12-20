#include "pane/Shortcuts.hpp"

#include "pane/Server.hpp"
#include "pane/ShortcutActions.hpp"
#include "pane/Wlroots.hpp"

namespace pane {

Shortcuts::Shortcuts(Server& server)
	: server_{server}, table_{shortcutActions()} {}

bool Shortcuts::handleKeyPress(const ShortcutKey& key) {
	if (capturing_) {
		finishCapture(key);
		return true;
	}
	return run(key);
}

void Shortcuts::handleModifierPress(std::uint32_t modifier, bool fresh) {
	if (fresh) {
		modifierOnlyKeys_ = modifier;
		modifierOnlyArmed_ = true;
	} else if (modifierOnlyArmed_) {
		modifierOnlyKeys_ |= modifier;
	}
}

void Shortcuts::handleModifierRelease() {
	if (!modifierOnlyArmed_) {
		return;
	}
	// One shot: releasing the remaining modifiers does not fire again.
	modifierOnlyArmed_ = false;
	const ShortcutKey key{modifierOnlyKeys_, 0};
	if (capturing_) {
		finishCapture(key);
		return;
	}
	run(key);
}

ShortcutTable::Result Shortcuts::setOverrides(
	const ShortcutTable::Overrides& overrides, std::string* detail) {
	std::vector<std::string> skipped;
	const ShortcutTable::Result result =
		table_.setOverrides(overrides, &skipped, detail);
	for (const std::string& id : skipped) {
		wlr_log(WLR_INFO, "Ignoring keys for unknown shortcut action %s",
			id.c_str());
	}
	if (result == ShortcutTable::Result::ok) {
		server_.emitShortcutsChanged();
	}
	return result;
}

bool Shortcuts::startCapture() {
	// The qt-i-lockscreen branch refuses the capture here while the
	// session is locked.
	if (capturing_) {
		return false;
	}
	capturing_ = true;
	modifierOnlyArmed_ = false;
	wlr_log(WLR_INFO, "Shortcut key capture started");
	return true;
}

void Shortcuts::cancelCapture() {
	if (!capturing_) {
		return;
	}
	capturing_ = false;
	wlr_log(WLR_INFO, "Shortcut key capture cancelled");
	server_.emitShortcutCaptured({});
}

bool Shortcuts::run(const ShortcutKey& key) {
	// The qt-i-lockscreen branch returns false here while the session is
	// locked: no action runs then, and the key reaches the lock screen.
	const ShortcutAction* action = table_.find(key);
	if (!action || !action->run) {
		return false;
	}
	wlr_log(WLR_DEBUG, "Shortcut %s runs %s", key.toString().c_str(),
		action->id.c_str());
	action->run(server_);
	return true;
}

void Shortcuts::finishCapture(const ShortcutKey& key) {
	capturing_ = false;
	const std::string text = key.toString();
	wlr_log(WLR_INFO, "Shortcut key capture got %s", text.c_str());
	server_.emitShortcutCaptured(text);
}

} // namespace pane
