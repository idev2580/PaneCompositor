// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ShortcutKey.hpp"
#include "pane/ShortcutTable.hpp"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

using pane::ShortcutAction;
using pane::ShortcutKey;
using pane::ShortcutTable;
namespace Modifier = pane::ShortcutModifier;

void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}

ShortcutKey key(const char* text) {
	const std::optional<ShortcutKey> parsed = ShortcutKey::parse(text);
	require(parsed.has_value(), text);
	return *parsed;
}

std::vector<ShortcutAction> sampleActions() {
	return {
		{"launcher.toggle", "Launcher", {"Super"}, {}},
		{"window.focus_next", "Next", {"Alt+F1"}, {}},
		{"session.quit", "Quit", {"Alt+Escape"}, {}},
	};
}

const ShortcutTable::Entry& entry(const ShortcutTable& table,
	const std::string& id) {
	for (const ShortcutTable::Entry& candidate : table.entries()) {
		if (candidate.action.id == id) {
			return candidate;
		}
	}
	require(false, "Missing action");
	std::abort();
}

void testParse() {
	require(key("Super") == ShortcutKey{Modifier::super, 0},
		"Super alone is a modifier-only key");
	require(key("Super").modifierOnly(), "Super alone has no keysym");
	require(key("Alt+F1") == ShortcutKey{Modifier::alt, XKB_KEY_F1},
		"Alt+F1 parses");
	require(key("Super+L") == key("Super+l"),
		"Letter keys are stored in lower case");
	require(key("super+l").toString() == "Super+l",
		"Modifier names ignore case and print in canonical form");
	require(key("Shift+Super+Alt+Ctrl+Left").toString() ==
			"Ctrl+Alt+Shift+Super+Left",
		"Modifiers print in a fixed order");
	require(key("Alt+Escape").toString() == "Alt+Escape",
		"Escape keeps its keysym name");
	require(key("Print").toString() == "Print", "A key without modifiers");
	require(!ShortcutKey::parse(""), "Empty text is invalid");
	require(!ShortcutKey::parse("Alt+"), "A trailing plus is invalid");
	require(!ShortcutKey::parse("Alt+NoSuchKey"), "Unknown keysym is invalid");
	require(!ShortcutKey::parse("F1+Alt"), "A key must come last");
	require(!ShortcutKey::parse("Alt+Alt+F1"), "Repeated modifier is invalid");
	require(!ShortcutKey::parse("Ctrl+Super_L"),
		"A modifier keysym is not a key");
	require(key("Ctrl+Alt+F3").reserved(), "Ctrl+Alt+F3 is reserved");
	require(!key("Ctrl+Alt+F13").reserved(), "Only F1..F12 are reserved");
	require(key("Ctrl+Alt+Super+F1").reserved(),
		"Super does not stop the keymap's VT switch");
	require(!key("Ctrl+Alt+Shift+F1").reserved(),
		"Shift turns the VT switch off in the keymap");
	require(!key("Alt+F3").reserved(), "Alt+F3 is not reserved");
	require(ShortcutKey::modifierForKeysym(XKB_KEY_Super_R) == Modifier::super,
		"Super_R is the Super modifier");
	require(ShortcutKey::modifierForKeysym(XKB_KEY_a) == 0,
		"Letters are not modifiers");
}

void testDefaults() {
	const ShortcutTable table{sampleActions()};
	require(table.find(key("Super")) &&
			table.find(key("Super"))->id == "launcher.toggle",
		"Defaults are active");
	require(table.find(key("Alt+F1"))->id == "window.focus_next",
		"Alt+F1 focuses the next window");
	require(!table.find(key("Alt+F2")), "Unbound keys find nothing");
}

void testOverrides() {
	ShortcutTable table{sampleActions()};
	std::vector<std::string> skipped;
	std::string detail;
	require(table.setOverrides({{"session.quit", {"Ctrl+Alt+Delete", "Alt+F4"}},
				{"future.action", {"Super+l"}}},
				&skipped, &detail) == ShortcutTable::Result::ok,
		"Valid overrides apply");
	require(skipped == std::vector<std::string>{"future.action"},
		"Unknown actions are skipped");
	require(!table.find(key("Alt+Escape")), "The old default is gone");
	require(table.find(key("Alt+F4"))->id == "session.quit",
		"An action can hold several keys");
	require(entry(table, "session.quit").keys.size() == 2,
		"Both keys are kept");

	// Moving Alt+F1 from focus_next to quit, as the settings app does.
	require(table.setOverrides({{"window.focus_next", {}},
				{"session.quit", {"Alt+F1"}}}) == ShortcutTable::Result::ok,
		"Moving a key in one call applies");
	require(table.find(key("Alt+F1"))->id == "session.quit",
		"The key moved");
	require(entry(table, "window.focus_next").keys.empty(),
		"An empty override means no keys");

	// An override wins over another action's default.
	require(table.setOverrides({{"session.quit", {"Alt+F1"}}}) ==
			ShortcutTable::Result::ok,
		"Override over a default applies");
	require(table.find(key("Alt+F1"))->id == "session.quit",
		"The override owns the key");
	require(entry(table, "window.focus_next").keys.empty(),
		"The default that lost its key has none left");

	require(table.setOverrides({}) == ShortcutTable::Result::ok,
		"Clearing overrides applies");
	require(table.find(key("Alt+F1"))->id == "window.focus_next",
		"Defaults come back");
}

void testRejections() {
	ShortcutTable table{sampleActions()};
	require(table.setOverrides({{"session.quit", {"Alt+F4"}}}) ==
			ShortcutTable::Result::ok,
		"Setup applies");
	require(table.setOverrides({{"session.quit", {"Alt+Bogus"}}}) ==
			ShortcutTable::Result::invalidKey,
		"Invalid key strings are rejected");
	require(table.setOverrides({{"session.quit", {"Ctrl+Alt+F2"}}}) ==
			ShortcutTable::Result::reservedKey,
		"VT keys are rejected");
	require(table.setOverrides({{"session.quit", {"Alt+F5"}},
				{"window.focus_next", {"Alt+F5"}}}) ==
			ShortcutTable::Result::conflict,
		"Two overrides with one key are rejected");
	require(table.find(key("Alt+F4"))->id == "session.quit",
		"A rejected call changes nothing");
	require(table.find(key("Alt+F1"))->id == "window.focus_next",
		"A rejected call keeps defaults");
}

} // namespace

int main() {
	testParse();
	testDefaults();
	testOverrides();
	testRejections();
	return EXIT_SUCCESS;
}
