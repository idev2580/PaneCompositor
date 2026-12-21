// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <BluezQt/Types>

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

class QTimer;

namespace BluezQt {
class Manager;
class PendingCall;
}

namespace pane::daemon {

class PairingAgent;

// Session-bus endpoint: org.pane.Settings.Bluetooth at
// /org/pane/Settings/Bluetooth. Wraps BlueZ through BluezQt. Power and
// pairing state are kept by BlueZ itself; nothing is stored in the
// daemon JSON (docs/design/ControlPanel.md D7/D9). The first adapter is
// the one controlled.
class BluetoothService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Bluetooth")

public:
	explicit BluetoothService(QObject* parent = nullptr);

	// Starts the asynchronous BluezQt initialization and registers the
	// pairing agent once BlueZ answers.
	void start();

public slots:
	bool GetAvailable();
	bool GetPowered();
	bool SetPowered(bool powered);
	// Adapter name other devices see (BlueZ Alias); "" without an adapter.
	QString GetAdapterName();
	bool SetAdapterName(const QString& name);
	// Whether other devices can find this one.
	bool GetDiscoverable();
	bool SetDiscoverable(bool discoverable);
	bool GetDiscovering();
	bool StartDiscovery();
	bool StopDiscovery();
	// One map per known/discovered device. Keys: address (s), name (s),
	// icon (s, freedesktop icon name), paired (b), connected (b),
	// state (s: "pairing", "connecting" or ""), error (s: why the last
	// pair/connect/disconnect/forget failed, or ""), trusted (b), blocked
	// (b), type (s, BluezQt::Device::typeToString), battery (i, percent,
	// -1 when the device reports none).
	QList<QVariantMap> GetDevices();
	bool Pair(const QString& address);
	bool Connect(const QString& address);
	bool Disconnect(const QString& address);
	bool Forget(const QString& address);
	// Device details for the settings application.
	bool SetTrusted(const QString& address, bool trusted);
	bool SetBlocked(const QString& address, bool blocked);
	// Renames the device on this computer (BlueZ Alias); "" restores the
	// name the device reports.
	bool SetDeviceName(const QString& address, const QString& name);
	// Answers a PairingRequested of kind "confirm" or "authorize".
	bool ReplyPairing(const QString& address, bool accept);
	// Answers a "pin"/"passkey" pairing request with what the user typed.
	bool ProvidePairingCode(const QString& address, const QString& code);
	// Stops a pairing in progress (e.g. while a passkey is displayed).
	bool CancelPairing(const QString& address);

signals:
	void AvailableChanged();
	void PoweredChanged();
	void DiscoveringChanged();
	void AdapterChanged();
	void DevicesChanged();
	void PairingRequested(const QString& address, const QString& name,
		const QString& kind, const QString& passkey);
	void PairingCancelled();

private:
	void watchAdapter(BluezQt::AdapterPtr adapter);
	// Connects only the device signals of values GetDevices() returns.
	// Manager::deviceChanged is not used: it fires for every property,
	// including the RSSI that changes constantly during discovery.
	void watchDevice(BluezQt::DevicePtr device);
	// Emits DevicesChanged once, devicesDelayMs after the first change.
	void scheduleDevicesChanged();
	// Registers the pairing agent with BlueZ and makes it the default.
	void registerAgent();
	// Shows state ("pairing", "connecting" or "" for none) for address
	// until call finishes; logs and records its error, if any.
	void watchCall(BluezQt::PendingCall* call, const QString& what,
		const QString& address, const QString& state);
	void setState(const QString& address, const QString& state);
	[[nodiscard]] BluezQt::AdapterPtr adapter() const;

	BluezQt::Manager* manager_;
	PairingAgent* agent_;
	QTimer* devicesTimer_;
	// In-progress operation and last failure text, by address.
	QHash<QString, QString> states_;
	QHash<QString, QString> errors_;
};

} // namespace pane::daemon
