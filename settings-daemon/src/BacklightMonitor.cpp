// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/BacklightMonitor.hpp"

#include <QDebug>
#include <QSocketNotifier>

#include <libudev.h>

#include <cstring>

namespace pane::daemon {

BacklightMonitor::BacklightMonitor(QObject* parent) : QObject{parent} {
	udev_ = udev_new();
	if (!udev_) {
		qWarning() << "Brightness: udev_new failed; external backlight changes are not watched";
		return;
	}
	monitor_ = udev_monitor_new_from_netlink(udev_, "udev");
	if (!monitor_) {
		qWarning() << "Brightness: udev monitor failed; external backlight changes are not watched";
		return;
	}
	if (udev_monitor_filter_add_match_subsystem_devtype(monitor_, "backlight", nullptr) < 0 ||
		udev_monitor_enable_receiving(monitor_) < 0) {
		qWarning() << "Brightness: udev monitor setup failed; external backlight changes are not watched";
		udev_monitor_unref(monitor_);
		monitor_ = nullptr;
		return;
	}
	const int fd = udev_monitor_get_fd(monitor_);
	if (fd < 0) {
		qWarning() << "Brightness: udev monitor has no descriptor; external backlight changes are not watched";
		udev_monitor_unref(monitor_);
		monitor_ = nullptr;
		return;
	}
	notifier_ = new QSocketNotifier{fd, QSocketNotifier::Read, this};
	connect(notifier_, &QSocketNotifier::activated, this, &BacklightMonitor::receive);
}

BacklightMonitor::~BacklightMonitor() {
	delete notifier_;
	if (monitor_) {
		udev_monitor_unref(monitor_);
	}
	if (udev_) {
		udev_unref(udev_);
	}
}

void BacklightMonitor::receive() {
	// One device per call, as powerdevil's UdevQt client; the notifier
	// fires again while more are queued.
	udev_device* device = udev_monitor_receive_device(monitor_);
	if (!device) {
		return;
	}
	const char* action = udev_device_get_action(device);
	const char* name = udev_device_get_sysname(device);
	if (action && name && std::strcmp(action, "change") == 0) {
		emit changed(QString::fromLocal8Bit(name));
	}
	udev_device_unref(device);
}

} // namespace pane::daemon
