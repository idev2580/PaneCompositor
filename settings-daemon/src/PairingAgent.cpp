#include "pane/daemon/PairingAgent.hpp"

#include <BluezQt/Device>

#include <QDBusObjectPath>
#include <QDebug>

namespace pane::daemon {

PairingAgent::PairingAgent(QObject* parent) : BluezQt::Agent{parent} {}

QDBusObjectPath PairingAgent::objectPath() const {
	return QDBusObjectPath{QStringLiteral("/org/pane/Settings/BluetoothAgent")};
}

BluezQt::Agent::Capability PairingAgent::capability() const {
	return DisplayYesNo;
}

void PairingAgent::requestConfirmation(BluezQt::DevicePtr device,
	const QString& passkey, const BluezQt::Request<>& request) {
	pending_.insert(device->address(), request);
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("confirm"), passkey);
}

void PairingAgent::requestAuthorization(
	BluezQt::DevicePtr device, const BluezQt::Request<>& request) {
	pending_.insert(device->address(), request);
	emit pairingRequested(
		device->address(), device->name(), QStringLiteral("authorize"), {});
}

void PairingAgent::authorizeService(BluezQt::DevicePtr device,
	const QString& uuid, const BluezQt::Request<>& request) {
	// Services of devices the user already paired are allowed; anything
	// else must go through pairing first.
	if (device->isPaired()) {
		request.accept();
		return;
	}
	qInfo() << "Bluetooth: rejecting service" << uuid << "for unpaired"
			<< device->address();
	request.reject();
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
	pending_.clear();
	emit pairingCancelled();
}

void PairingAgent::release() {
	pending_.clear();
}

bool PairingAgent::reply(const QString& address, bool accept) {
	const auto it = pending_.constFind(address);
	if (it == pending_.constEnd()) {
		return false;
	}
	if (accept) {
		it->accept();
	} else {
		it->reject();
	}
	pending_.erase(it);
	return true;
}

} // namespace pane::daemon
