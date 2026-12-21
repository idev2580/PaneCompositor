// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/ShortcutTable.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace pane {
namespace {

bool contains(const std::vector<ShortcutKey>& keys, const ShortcutKey& key) {
	return std::find(keys.begin(), keys.end(), key) != keys.end();
}

} // namespace

ShortcutTable::ShortcutTable(std::vector<ShortcutAction> actions) {
	std::vector<ShortcutKey> used;
	entries_.reserve(actions.size());
	for (ShortcutAction& action : actions) {
		Entry entry{std::move(action), {}};
		for (const std::string& text : entry.action.defaultKeys) {
			const std::optional<ShortcutKey> key = ShortcutKey::parse(text);
			if (!key || key->reserved() || contains(used, *key)) {
				continue;
			}
			used.push_back(*key);
			entry.keys.push_back(*key);
		}
		entries_.push_back(std::move(entry));
	}
}

ShortcutTable::Result ShortcutTable::setOverrides(const Overrides& overrides,
	std::vector<std::string>* skipped, std::string* detail) {
	std::vector<std::optional<std::vector<ShortcutKey>>> overridden(
		entries_.size());
	std::vector<ShortcutKey> claimed;
	for (const auto& [id, texts] : overrides) {
		const auto entry = std::find_if(entries_.begin(), entries_.end(),
			[&id](const Entry& candidate) { return candidate.action.id == id; });
		if (entry == entries_.end()) {
			if (skipped) {
				skipped->push_back(id);
			}
			continue;
		}
		std::vector<ShortcutKey> keys;
		for (const std::string& text : texts) {
			const std::optional<ShortcutKey> key = ShortcutKey::parse(text);
			if (!key) {
				if (detail) {
					*detail = "Invalid key \"" + text + "\" for " + id;
				}
				return Result::invalidKey;
			}
			if (key->reserved()) {
				if (detail) {
					*detail = "Key " + key->toString() +
						" is reserved for virtual terminal switching";
				}
				return Result::reservedKey;
			}
			if (contains(keys, *key)) {
				continue;
			}
			if (contains(claimed, *key)) {
				if (detail) {
					*detail = "Key " + key->toString() +
						" is set for two actions";
				}
				return Result::conflict;
			}
			claimed.push_back(*key);
			keys.push_back(*key);
		}
		overridden[static_cast<std::size_t>(entry - entries_.begin())] =
			std::move(keys);
	}
	// Defaults of actions without an override, minus keys an override took.
	for (std::size_t index = 0; index < entries_.size(); ++index) {
		if (overridden[index]) {
			continue;
		}
		std::vector<ShortcutKey> keys;
		for (const std::string& text : entries_[index].action.defaultKeys) {
			const std::optional<ShortcutKey> key = ShortcutKey::parse(text);
			if (!key || key->reserved() || contains(claimed, *key)) {
				continue;
			}
			claimed.push_back(*key);
			keys.push_back(*key);
		}
		overridden[index] = std::move(keys);
	}
	for (std::size_t index = 0; index < entries_.size(); ++index) {
		entries_[index].keys = std::move(*overridden[index]);
	}
	return Result::ok;
}

const ShortcutAction* ShortcutTable::find(
	const ShortcutKey& key) const noexcept {
	for (const Entry& entry : entries_) {
		if (contains(entry.keys, key)) {
			return &entry.action;
		}
	}
	return nullptr;
}

} // namespace pane
