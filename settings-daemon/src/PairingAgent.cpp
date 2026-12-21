// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/PairingAgent.hpp"

#include <BluezQt/Device>

#include <QDBusObjectPath>
#include <QDebug>
#include <QRegularExpression>

namespace pane::daemon {

PairingAgent::PairingAgent(QObject* parent) : BluezQt::Agent{parent} {}

QDBusObjectPath PairingAgent::objectPath() const {
	return QDBusObjectPath{QStringLiteral("/org/pane/Settings/BluetoothAgent")};
}

BluezQt::Agent::Capability PairingAgent::capability() const {
	return DisplayYesNo;
}

void PairingAgent::dropParked(const QString& address) {
	serviceRequests_.remove(address);
	if (const auto it = pending_.find(address); it != pending_.end()) {
		it->cancel();
		pending_.erase(it);
	}
	if (const auto it = pinCodes_.find(address); it != pinCodes_.end()) {
		it->cancel();
		pinCodes_.erase(it);
	}
	if (const auto it = passkeys_.find(address); it != passkeys_.end()) {
		it->cancel();
		passkeys_.erase(it);
	}
}

void PairingAgent::requestConfirmation(BluezQt::DevicePtr device,
	const QString& passkey, const BluezQt::Request<>& request) {
	dropParked(device->address());
	pending_.insert(device->address(), request);
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("confirm"), passkey);
}

void PairingAgent::requestPinCode(
	BluezQt::DevicePtr device, const BluezQt::Request<QString>& request) {
	dropParked(device->address());
	pinCodes_.insert(device->address(), request);
	emit pairingRequested(device->address(), device->name(), QStringLiteral("pin"), {});
}

void PairingAgent::requestPasskey(
	BluezQt::DevicePtr device, const BluezQt::Request<quint32>& request) {
	dropParked(device->address());
	passkeys_.insert(device->address(), request);
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("passkey"), {});
}

void PairingAgent::requestAuthorization(
	BluezQt::DevicePtr device, const BluezQt::Request<>& request) {
	dropParked(device->address());
	pending_.insert(device->address(), request);
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("authorize"), {});
}

void PairingAgent::authorizeService(BluezQt::DevicePtr device,
	const QString& uuid, const BluezQt::Request<>& request) {
	// BlueZ asks only for devices that are not trusted. As bluedevil does
	// (kded/bluezagent.cpp authorizeService): a paired device the user
	// made untrusted is refused silently, anything else is asked.
	if (device->isPaired() && !device->isTrusted()) {
		qInfo() << "Bluetooth: refusing service" << uuid
				<< "of untrusted paired device" << device->address();
		request.reject();
		return;
	}
	dropParked(device->address());
	pending_.insert(device->address(), request);
	serviceRequests_.insert(device->address());
	// Its own kind: the question is about using a service, not pairing.
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("service"), {});
}

void PairingAgent::displayPasskey(
	BluezQt::DevicePtr device, const QString& passkey, const QString&) {
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("display"), passkey);
}

void PairingAgent::displayPinCode(
	BluezQt::DevicePtr device, const QString& pinCode) {
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("display"), pinCode);
}

void PairingAgent::cancel() {
	// BlueZ cancelled its outstanding request; nothing is to be answered.
	pending_.clear();
	pinCodes_.clear();
	passkeys_.clear();
	serviceRequests_.clear();
	emit pairingCancelled();
}

void PairingAgent::release() {
	pending_.clear();
	pinCodes_.clear();
	passkeys_.clear();
	serviceRequests_.clear();
	emit pairingCancelled();
}

bool PairingAgent::reply(const QString& address, bool accept) {
	if (!accept && (pinCodes_.contains(address) || passkeys_.contains(address))) {
		dropParked(address);
		return true;
	}
	const auto it = pending_.constFind(address);
	if (it == pending_.constEnd()) {
		return false;
	}
	const bool pairing = !serviceRequests_.remove(address);
	if (accept) {
		it->accept();
	} else {
		it->reject();
	}
	pending_.erase(it);
	if (accept && pairing) {
		emit pairingAccepted(address);
	}
	return true;
}

bool PairingAgent::provideCode(const QString& address, const QString& code) {
	if (const auto it = pinCodes_.find(address); it != pinCodes_.end()) {
		// BlueZ Agent1 RequestPinCode: 1 to 16 characters; bluetoothd
		// checks the length in bytes (src/agent.c pincode_reply), and
		// bluedevil allows only letters and digits (requestpin.cpp).
		static const QRegularExpression allowed{QStringLiteral("^[A-Za-z0-9]{1,16}$")};
		if (!allowed.match(code).hasMatch()) {
			return false;
		}
		it->accept(code);
		pinCodes_.erase(it);
		emit pairingAccepted(address);
		return true;
	}
	if (const auto it = passkeys_.find(address); it != passkeys_.end()) {
		bool ok = false;
		const uint passkey = code.toUInt(&ok);
		// BlueZ Agent1 RequestPasskey: a number from 0 to 999999.
		if (!ok || passkey > 999999) {
			return false;
		}
		it->accept(passkey);
		passkeys_.erase(it);
		emit pairingAccepted(address);
		return true;
	}
	return false;
}

} // namespace pane::daemon
