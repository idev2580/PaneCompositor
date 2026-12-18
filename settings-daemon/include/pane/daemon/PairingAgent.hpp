#pragma once

#include <BluezQt/Agent>
#include <BluezQt/Request>

#include <QHash>
#include <QString>

namespace pane::daemon {

// BlueZ pairing agent (org.bluez.Agent1, exported by BluezQt) with the
// DisplayYesNo capability: the user confirms a shown passkey or an
// incoming pairing request. Every request is parked by device address
// and answered later through reply(); the shell asks the user.
class PairingAgent : public BluezQt::Agent {
	Q_OBJECT

public:
	explicit PairingAgent(QObject* parent = nullptr);

	QDBusObjectPath objectPath() const override;
	Capability capability() const override;

	void requestConfirmation(BluezQt::DevicePtr device, const QString& passkey,
		const BluezQt::Request<>& request) override;
	void requestAuthorization(
		BluezQt::DevicePtr device, const BluezQt::Request<>& request) override;
	void authorizeService(BluezQt::DevicePtr device, const QString& uuid,
		const BluezQt::Request<>& request) override;
	void displayPasskey(BluezQt::DevicePtr device, const QString& passkey,
		const QString& entered) override;
	void displayPinCode(
		BluezQt::DevicePtr device, const QString& pinCode) override;
	void cancel() override;
	void release() override;

	// Answers the parked request for address. False when none is parked.
	bool reply(const QString& address, bool accept);

signals:
	// kind: "confirm" (passkey must match the remote device),
	// "authorize" (incoming pairing), "display" (show passkey/PIN only).
	void pairingRequested(const QString& address, const QString& name,
		const QString& kind, const QString& passkey);
	void pairingCancelled();

private:
	QHash<QString, BluezQt::Request<>> pending_;
};

} // namespace pane::daemon
