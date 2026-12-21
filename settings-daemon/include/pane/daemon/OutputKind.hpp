// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QString>

namespace pane::daemon {

// Classifies compositor outputs by their DRM connector name
// (e.g. "eDP-1"). Built-in panels use the eDP, LVDS or DSI connector
// types; every other connector (HDMI-A, DP, DVI, ...) is external.
// Nested/headless backends name outputs differently and never match.
class OutputKind {
public:
	[[nodiscard]] static bool isInternalConnector(const QString& name);
};

} // namespace pane::daemon
