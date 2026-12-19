#pragma once

#include <QDBusPendingCall>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSharedPointer>
#include <QString>
#include <QVariantMap>

class QTimer;

namespace NetworkManager {
class WirelessDevice;
class WirelessNetwork;
}

namespace pane::daemon {

class WifiSecretAgent;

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
	// The SSID comes from the active connection, so it is known while
	// connecting, before an access point is associated.
	QVariantMap GetActiveNetwork();
	// One map per visible network, sorted (NetworkOrder.hpp). Keys:
	// ssid (s), strength (i), secured (b), known (b, a saved profile
	// exists), active (b, the device's current connection, connecting
	// or connected), state (s: "connecting", "connected" or ""), error
	// (s: why the last attempt for this SSID failed, or "").
	QList<QVariantMap> GetNetworks();
	bool RequestScan();
	// Activates the saved profile for ssid if one exists (password is
	// ignored); otherwise creates a new profile with the password.
	bool Connect(const QString& ssid, const QString& password);
	// Joins a network that does not broadcast its SSID: activates the
	// saved profile for ssid, or creates one marked hidden. security is
	// "none", "psk" (WPA/WPA2 personal), "sae" (WPA3 personal) or "wep".
	bool ConnectHidden(const QString& ssid, const QString& security, const QString& password);
	bool Disconnect();
	// SSID waiting for a password asked by NetworkManager (for example a
	// network saved by Plasma, whose password Pane cannot read), or "".
	QString GetPasswordRequest();
	bool ProvidePassword(const QString& ssid, const QString& password);
	bool CancelPasswordRequest(const QString& ssid);

signals:
	void WifiAvailableChanged();
	void WifiEnabledChanged();
	void ActiveNetworkChanged();
	void NetworksChanged();
	void PasswordRequested(const QString& ssid);
	void PasswordRequestEnded();

private:
	void attachDevice();
	void watchDevice();
	QString savedConnectionPath(const QString& ssid) const;
	// Emits NetworksChanged once, networksDelayMs after the first change.
	void scheduleNetworksChanged();
	void watchNetwork(const QSharedPointer<NetworkManager::WirelessNetwork>& network);
	// Emits ActiveNetworkChanged only when GetActiveNetwork() differs from
	// the last emitted value.
	void updateActiveNetwork();
	// Logs the error of an asynchronous NetworkManager call, if any, and
	// records it as the failure of ssid.
	void watchCall(const QDBusPendingCall& call, const QString& what,
		const QString& ssid);
	void handleDeviceState(int newState, int reason);

	QSharedPointer<NetworkManager::WirelessDevice> device_;
	// Collects bursts of list changes (a scan reports each access point
	// separately) into one NetworksChanged.
	QTimer* networksTimer_;
	QVariantMap lastActive_;
	WifiSecretAgent* secretAgent_;
	// SSID of the connection the device is activating or has activated.
	QString deviceSsid_;
	// Connection the Wi-Fi device last started activating.
	QString deviceConnectionPath_;
	// Last failure text by SSID; cleared on a new attempt or success.
	QHash<QString, QString> failures_;
};

} // namespace pane::daemon
