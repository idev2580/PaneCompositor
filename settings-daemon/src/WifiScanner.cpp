// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/WifiScanner.hpp"

#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/WirelessDevice>

#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QTimer>

#include <algorithm>

namespace pane::daemon {

WifiScanner::WifiScanner(QObject* parent)
	: QObject{parent}, retry_{new QTimer{this}}, giveUp_{new QTimer{this}} {
	retry_->setSingleShot(true);
	connect(retry_, &QTimer::timeout, this, &WifiScanner::requestScan);
	giveUp_->setSingleShot(true);
	giveUp_->setInterval(giveUpMs);
	connect(giveUp_, &QTimer::timeout, this, [this] {
		if (scanning_) {
			qWarning() << "Network: the scan did not report its end";
			++serial_;
			setScanning(false);
		}
	});
}

void WifiScanner::setDevice(const QSharedPointer<NetworkManager::WirelessDevice>& device) {
	if (device_ == device) {
		return;
	}
	if (device_) {
		disconnect(device_.data(), nullptr, this, nullptr);
	}
	device_ = device;
	retry_->stop();
	++serial_;
	setScanning(false);
	if (device_) {
		connect(device_.data(), &NetworkManager::WirelessDevice::lastScanChanged, this,
			[this] {
				if (scanning_ && device_ && device_->lastScan() != previousLastScan_) {
					setScanning(false);
				}
			});
		// A device that becomes unusable (Wi-Fi switched off) never
		// finishes the scan it was asked for.
		connect(device_.data(), &NetworkManager::Device::stateChanged, this, [this] {
			if (device_ && device_->state() <= NetworkManager::Device::Unavailable) {
				retry_->stop();
				++serial_;
				setScanning(false);
			}
		});
	}
}

void WifiScanner::requestScan() {
	if (!device_ || device_->state() <= NetworkManager::Device::Unavailable) {
		return;
	}
	if (scanning_) {
		return; // the running scan delivers the fresh list
	}
	const QDateTime now = QDateTime::currentDateTime();
	qint64 waitMs = 0;
	for (const QDateTime& last : {device_->lastScan(), device_->lastRequestScan(), lastRequest_}) {
		if (last.isValid()) {
			waitMs = std::max(waitMs, rateLimitMs - last.msecsTo(now));
		}
	}
	if (waitMs > 0) {
		// Not restarted when already pending: the earlier time stands.
		if (!retry_->isActive()) {
			retry_->start(static_cast<int>(std::min<qint64>(waitMs, rateLimitMs)));
		}
		return;
	}
	startScan();
}

void WifiScanner::startScan() {
	retry_->stop();
	previousLastScan_ = device_->lastScan();
	lastRequest_ = QDateTime::currentDateTime();
	const quint64 serial = ++serial_;
	setScanning(true);
	auto* watcher = new QDBusPendingCallWatcher{device_->requestScan(), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, serial](QDBusPendingCallWatcher* finished) {
			finished->deleteLater();
			if (serial != serial_) {
				return;
			}
			if (finished->isError()) {
				qWarning() << "Network: scan request failed:" << finished->error().message();
				setScanning(false);
				return;
			}
			// Before NetworkManager 1.12 LastScan does not exist, and the
			// accepted request is all that is known (plasma-nm does the same).
			if (!NetworkManager::checkVersion(1, 12, 0) ||
				(device_ && device_->lastScan() != previousLastScan_)) {
				setScanning(false);
			}
		});
}

void WifiScanner::setScanning(bool scanning) {
	if (scanning) {
		giveUp_->start();
	} else {
		giveUp_->stop();
	}
	if (scanning_ == scanning) {
		return;
	}
	scanning_ = scanning;
	emit scanningChanged();
}

} // namespace pane::daemon
