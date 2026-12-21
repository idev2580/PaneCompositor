// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QList>
#include <QStringList>
#include <QVariantMap>

namespace pane::daemon {

// Discovers installed Wayland virtual keyboards / input methods using the
// same freedesktop desktop entry convention as KDE Plasma Wayland (KWin):
// `.desktop` entries declaring `X-KDE-Wayland-VirtualKeyboard=true`.
class VirtualKeyboardCatalog final {
public:
	// Returns the XDG applications directories in search priority order.
	[[nodiscard]] static QStringList defaultDirectories();

	// Scans `directories` (higher priority first) and returns entries sorted
	// by display name. Each entry contains `"id"` (absolute .desktop path)
	// and `"name"` (localized desktop entry Name).
	[[nodiscard]] static QList<QVariantMap> list(
		const QStringList& directories = defaultDirectories());
};

} // namespace pane::daemon
