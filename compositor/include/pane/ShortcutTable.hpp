// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/ShortcutAction.hpp"
#include "pane/ShortcutKey.hpp"

#include <map>
#include <string>
#include <vector>

namespace pane {

// The current keys of every shortcut action. Each action has its default
// keys unless an override replaces them; an empty override means "no
// keys". One key belongs to at most one action.
class ShortcutTable final {
public:
	using Overrides = std::map<std::string, std::vector<std::string>>;

	struct Entry {
		ShortcutAction action;
		std::vector<ShortcutKey> keys;
	};

	enum class Result {
		ok,
		// A key string does not parse.
		invalidKey,
		// A key is Ctrl+Alt+F1..F12.
		reservedKey,
		// Two overridden actions claim the same key.
		conflict,
	};

	// Default keys that fail to parse or collide with an earlier action's
	// default are dropped (a programming error in ShortcutActions.cpp; the
	// unit test guards against it).
	explicit ShortcutTable(std::vector<ShortcutAction> actions);

	// Replaces every override at once. Actions missing from `overrides`
	// return to their defaults; unknown action IDs are skipped and listed
	// in `skipped`. An overridden key wins over another action's default
	// key (that default is dropped); two overrides claiming the same key
	// fail. On failure nothing changes and `detail` names the problem.
	Result setOverrides(const Overrides& overrides,
		std::vector<std::string>* skipped = nullptr,
		std::string* detail = nullptr);

	[[nodiscard]] const ShortcutAction* find(
		const ShortcutKey& key) const noexcept;
	[[nodiscard]] const std::vector<Entry>& entries() const noexcept {
		return entries_;
	}

private:
	std::vector<Entry> entries_;
};

} // namespace pane
