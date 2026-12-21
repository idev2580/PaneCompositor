// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace pane {

class Server;

// One compositor action that a shortcut can run. The settings app lists
// every action, shows `label`, and lets the user replace the keys.
// Default keys use the ShortcutKey text form.
struct ShortcutAction {
	std::string id;
	std::string label;
	std::vector<std::string> defaultKeys;
	std::function<void(Server&)> run;
};

} // namespace pane
