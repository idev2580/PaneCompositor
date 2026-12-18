#pragma once

#include <QDBusPendingCall>
#include <QList>
#include <QObject>
#include <QSharedPointer>
#include <QString>
#include <QVariantMap>

class QTimer;

namespace NetworkManager {
class WirelessDevice;
}

namespace pane::daemon {

// Session-bus endpoint: org.pane.Settings.Network at
// /org/pane/Settings/Network. Wraps NetworkManager through
// NetworkManagerQt. Nothing is stored in the daemon JSON: NetworkManager
// already keeps the wireless switch and the connection profiles
// (including Wi-Fi passwords), see docs/design/ControlPanel.md D7/D8.
// Only the first Wi-Fi device is managed.
class NetworkService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Network")

public:
	explicit NetworkService(QObject* parent = nullptr);

public slots:
	// True when a Wi-Fi device exists and its hardware switch is on.
	bool GetWifiAvailable();
	bool GetWifiEnabled();
	bool SetWifiEnabled(bool enabled);
	// Keys: ssid (s), strength (i, percent), state (s: "disconnected",
	// "connecting", "connected"). Empty map without an active network.
	QVariantMap GetActiveNetwork();
	// One map per visible network. Keys: ssid (s), strength (i),
	// secured (b), known (b, a saved profile exists), active (b).
	QList<QVariantMap> GetNetworks();
	bool RequestScan();
	// Activates the saved profile for ssid if one exists (password is
	// ignored); otherwise creates a new profile with the password.
	bool Connect(const QString& ssid, const QString& password);
	bool Disconnect();

signals:
	void WifiAvailableChanged();
	void WifiEnabledChanged();
	void ActiveNetworkChanged();
	void NetworksChanged();

private:
	void attachDevice();
	void watchDevice();
	QString savedConnectionPath(const QString& ssid) const;
	// Emits NetworksChanged once, networksDelayMs after the first change.
	void scheduleNetworksChanged();
	// Emits ActiveNetworkChanged only when GetActiveNetwork() differs from
	// the last emitted value.
	void updateActiveNetwork();
	// Logs the error of an asynchronous NetworkManager call, if any.
	void logFailure(const QDBusPendingCall& call, const QString& what);

	QSharedPointer<NetworkManager::WirelessDevice> device_;
	// Collects bursts of list changes (a scan reports each access point
	// separately) into one NetworksChanged.
	QTimer* networksTimer_;
	QVariantMap lastActive_;
};

} // namespace pane::daemon
