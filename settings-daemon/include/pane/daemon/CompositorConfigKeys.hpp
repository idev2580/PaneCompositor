// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QStringList>
#include <QVariantMap>

namespace pane::daemon {

// The a{sv} keys that org.pane.Compositor.Display.ApplyOutput accepts.
// The daemon keeps its own keys (auto_rotate, rotation_offset, touch) in
// the same per-monitor map, so every config bound for the compositor goes
// through filter() first.
class CompositorConfigKeys {
public:
	[[nodiscard]] static const QStringList& known();
	// Returns config with only the known keys. dropped, when given,
	// receives the keys that were removed.
	[[nodiscard]] static QVariantMap filter(const QVariantMap& config,
		QStringList* dropped = nullptr);
};

} // namespace pane::daemon
