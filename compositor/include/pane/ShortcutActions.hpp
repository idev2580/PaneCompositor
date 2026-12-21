// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/ShortcutAction.hpp"

#include <vector>

namespace pane {

// Every action a shortcut can run, with its default keys. This is the
// only place to add one: the settings daemon and the settings app pick
// new actions up from org.pane.Compositor.Shortcuts.ListActions.
// Ctrl+Alt+F1..F12 (virtual terminal switching) is fixed and is not an
// action (docs/design/Shortcuts.md D2).
[[nodiscard]] std::vector<ShortcutAction> shortcutActions();

} // namespace pane
