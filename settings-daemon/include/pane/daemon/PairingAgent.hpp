// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <BluezQt/Agent>
#include <BluezQt/Request>

#include <QHash>
#include <QSet>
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
	void requestPinCode(
		BluezQt::DevicePtr device, const BluezQt::Request<QString>& request) override;
	void requestPasskey(
		BluezQt::DevicePtr device, const BluezQt::Request<quint32>& request) override;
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

	// Answers the parked yes/no request for address. False when none is
	// parked. For a parked PIN/passkey request, accept=false cancels it.
	bool reply(const QString& address, bool accept);
	// Answers a parked "pin"/"passkey" request with the code the user typed.
	bool provideCode(const QString& address, const QString& code);

signals:
	// kind: "confirm" (passkey must match the remote device),
	// "authorize" (incoming pairing), "service" (an untrusted device
	// wants to use a service),
	// "display" (show passkey/PIN only), "pin" (type a PIN code),
	// "passkey" (type a 6-digit passkey).
	void pairingRequested(const QString& address, const QString& name,
		const QString& kind, const QString& passkey);
	void pairingCancelled();
	// The user accepted pairing with address (not a single service use).
	void pairingAccepted(const QString& address);

private:
	// Cancels every parked request of address (a newer one replaces it).
	void dropParked(const QString& address);

	QHash<QString, BluezQt::Request<>> pending_;
	QHash<QString, BluezQt::Request<QString>> pinCodes_;
	QHash<QString, BluezQt::Request<quint32>> passkeys_;
	// Addresses whose parked request in pending_ is a "service" one.
	QSet<QString> serviceRequests_;
};

} // namespace pane::daemon
