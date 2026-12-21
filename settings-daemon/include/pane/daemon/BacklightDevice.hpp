// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QString>

#include <optional>

namespace pane::daemon {

// The built-in panel's kernel backlight (/sys/class/backlight/<name>).
// Reading uses sysfs directly; writing goes through systemd-logind's
// org.freedesktop.login1.Session.SetBrightness on the caller's session
// ("/org/freedesktop/login1/session/auto"), which lets an unprivileged
// process change the backlight.
class BacklightDevice {
public:
	// Picks the device to drive. The kernel ABI documents the "type"
	// attribute; firmware interfaces are preferred over platform ones,
	// and those over raw driver interfaces.
	[[nodiscard]] static std::optional<BacklightDevice> find(
		const QString& sysfsRoot = QStringLiteral("/sys/class/backlight"));

	[[nodiscard]] const QString& name() const { return name_; }
	[[nodiscard]] std::optional<double> brightness() const;
	bool setBrightness(double fraction) const;

private:
	BacklightDevice(QString name, QString directory);
	[[nodiscard]] std::optional<unsigned> readNumber(const QString& file) const;

	QString name_;
	QString directory_;
};

} // namespace pane::daemon
