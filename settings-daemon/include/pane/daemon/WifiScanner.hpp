// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDateTime>
#include <QObject>
#include <QSharedPointer>

class QTimer;

namespace NetworkManager {
class WirelessDevice;
}

namespace pane::daemon {

// Requests Wi-Fi scans the way plasma-nm does (libs/handler.cpp
// requestScan, checkRequestScanRateLimit, watchWifiScanCompletion):
// - NetworkManager refuses a scan request that follows the last one too
//   closely, so a request within rateLimitMs of the last finished scan or
//   of the last request is postponed until that time has passed;
// - a scan counts as running from an accepted request until the device's
//   LastScan property changes (NetworkManager 1.12 and later).
// docs/design/ControlPanel.md D50.
class WifiScanner final : public QObject {
	Q_OBJECT

public:
	static constexpr int rateLimitMs = 10000;
	static constexpr int giveUpMs = 30000;

	explicit WifiScanner(QObject* parent = nullptr);

	// The device to scan with; a null device stops everything.
	void setDevice(const QSharedPointer<NetworkManager::WirelessDevice>& device);
	// Scans now, or as soon as NetworkManager allows it.
	void requestScan();
	[[nodiscard]] bool scanning() const { return scanning_; }

signals:
	void scanningChanged();

private:
	void startScan();
	void setScanning(bool scanning);

	QSharedPointer<NetworkManager::WirelessDevice> device_;
	QTimer* retry_;
	// Ends a scan whose LastScan change never comes (a driver that
	// reports nothing), so the panel does not show scanning forever.
	QTimer* giveUp_;
	// LastScan before the request in flight; the scan ended once it differs.
	QDateTime previousLastScan_;
	// Requests sent by this daemon, for NetworkManager versions whose
	// LastRequestScan is not readable.
	QDateTime lastRequest_;
	bool scanning_ = false;
	// Counts requests so a late reply of an older one is ignored.
	quint64 serial_ = 0;
};

} // namespace pane::daemon
