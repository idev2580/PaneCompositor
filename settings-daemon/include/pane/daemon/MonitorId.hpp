// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QString>
#include <QVariantMap>

namespace pane::daemon {

// Stable identity for one connected monitor: the connector (input port,
// e.g. "DP-1") plus the monitor name and serial from the compositor's
// output info (EDID on DRM). IDs are opaque storage keys; they are only
// ever compared, never parsed, so no escaping is needed. Format:
// "mon:<connector>|<name>|<serial>" with empty parts allowed. <name> is
// "make model", falling back to the compositor description when both are
// empty. Monitors without any EDID data still get distinct IDs per port.
class MonitorId {
public:
	[[nodiscard]] static QString fromInfo(const QString& connector,
		const QVariantMap& info);
	[[nodiscard]] static bool isMonitorId(const QString& value);
};

} // namespace pane::daemon
