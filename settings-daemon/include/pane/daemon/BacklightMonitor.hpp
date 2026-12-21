// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>

struct udev;
struct udev_monitor;
class QSocketNotifier;

namespace pane::daemon {

// Reports kernel "change" events of backlight devices. The kernel sends
// one for every write to the sysfs brightness file (another program, or
// our own logind SetBrightness) and when a driver reports a hotkey
// change; firmware that changes the panel without telling the driver
// sends none. Uses a libudev monitor on the "udev" netlink
// source filtered to the "backlight" subsystem, as powerdevil does
// (daemon/controllers/udevqtclient.cpp, backlightbrightness.cpp).
class BacklightMonitor : public QObject {
	Q_OBJECT

public:
	explicit BacklightMonitor(QObject* parent = nullptr);
	~BacklightMonitor() override;

signals:
	// name is the device's directory under /sys/class/backlight.
	void changed(const QString& name);

private:
	void receive();

	udev* udev_{};
	udev_monitor* monitor_{};
	QSocketNotifier* notifier_{};
};

} // namespace pane::daemon
