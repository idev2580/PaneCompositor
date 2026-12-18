#include "pane/daemon/BluetoothService.hpp"

#include "pane/daemon/PairingAgent.hpp"

#include <BluezQt/Adapter>
#include <BluezQt/Device>
#include <BluezQt/InitManagerJob>
#include <BluezQt/Manager>
#include <BluezQt/PendingCall>

#include <QDebug>

namespace pane::daemon {

BluetoothService::BluetoothService(QObject* parent)
	: QObject{parent},
	  manager_{new BluezQt::Manager{this}},
	  agent_{new PairingAgent{this}} {
	connect(agent_, &PairingAgent::pairingRequested, this,
		&BluetoothService::PairingRequested);
	connect(agent_, &PairingAgent::pairingCancelled, this,
		&BluetoothService::PairingCancelled);
	connect(manager_, &BluezQt::Manager::operationalChanged, this,
		[this] { emit AvailableChanged(); });
	connect(manager_, &BluezQt::Manager::adapterAdded, this,
		[this](BluezQt::AdapterPtr added) {
			watchAdapter(added);
			emit AvailableChanged();
			emit PoweredChanged();
		});
	connect(manager_, &BluezQt::Manager::adapterRemoved, this, [this] {
		emit AvailableChanged();
		emit PoweredChanged();
		emit DevicesChanged();
	});
	connect(manager_, &BluezQt::Manager::deviceAdded, this,
		&BluetoothService::DevicesChanged);
	connect(manager_, &BluezQt::Manager::deviceRemoved, this,
		&BluetoothService::DevicesChanged);
	connect(manager_, &BluezQt::Manager::deviceChanged, this,
		&BluetoothService::DevicesChanged);
}

void BluetoothService::start() {
	BluezQt::InitManagerJob* job = manager_->init();
	connect(job, &BluezQt::InitManagerJob::result, this,
		[this](BluezQt::InitManagerJob* finished) {
			if (finished->error()) {
				qInfo() << "Bluetooth: BlueZ unavailable:"
						<< finished->errorText();
				return;
			}
			for (const BluezQt::AdapterPtr& each : manager_->adapters()) {
				watchAdapter(each);
			}
			manager_->registerAgent(agent_);
			manager_->requestDefaultAgent(agent_);
			qInfo() << "Bluetooth: ready, adapters:"
					<< manager_->adapters().size();
			emit AvailableChanged();
			emit PoweredChanged();
			emit DiscoveringChanged();
			emit DevicesChanged();
		});
	job->start();
}

void BluetoothService::watchAdapter(BluezQt::AdapterPtr watched) {
	connect(watched.data(), &BluezQt::Adapter::poweredChanged, this,
		&BluetoothService::PoweredChanged);
	connect(watched.data(), &BluezQt::Adapter::discoveringChanged, this,
		&BluetoothService::DiscoveringChanged);
}

BluezQt::AdapterPtr BluetoothService::adapter() const {
	const QList<BluezQt::AdapterPtr> adapters = manager_->adapters();
	return adapters.isEmpty() ? BluezQt::AdapterPtr{} : adapters.first();
}

bool BluetoothService::GetAvailable() {
	return manager_->isOperational() && adapter();
}

bool BluetoothService::GetPowered() {
	const BluezQt::AdapterPtr current = adapter();
	return current && current->isPowered();
}

bool BluetoothService::SetPowered(bool powered) {
	const BluezQt::AdapterPtr current = adapter();
	if (!current) {
		return false;
	}
	if (powered && manager_->isBluetoothBlocked()) {
		// rfkill soft block keeps the adapter off even when powered.
		manager_->setBluetoothBlocked(false);
	}
	current->setPowered(powered);
	return true;
}

bool BluetoothService::GetDiscovering() {
	const BluezQt::AdapterPtr current = adapter();
	return current && current->isDiscovering();
}

bool BluetoothService::StartDiscovery() {
	const BluezQt::AdapterPtr current = adapter();
	if (!current || !current->isPowered()) {
		return false;
	}
	current->startDiscovery();
	return true;
}

bool BluetoothService::StopDiscovery() {
	const BluezQt::AdapterPtr current = adapter();
	if (!current) {
		return false;
	}
	current->stopDiscovery();
	return true;
}

QList<QVariantMap> BluetoothService::GetDevices() {
	QList<QVariantMap> result;
	const BluezQt::AdapterPtr current = adapter();
	if (!current) {
		return result;
	}
	for (const BluezQt::DevicePtr& device : current->devices()) {
		result.append(QVariantMap{
			{QStringLiteral("address"), device->address()},
			{QStringLiteral("name"), device->friendlyName()},
			{QStringLiteral("icon"), device->icon()},
			{QStringLiteral("paired"), device->isPaired()},
			{QStringLiteral("connected"), device->isConnected()},
		});
	}
	return result;
}

bool BluetoothService::Pair(const QString& address) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	BluezQt::PendingCall* call = device->pair();
	connect(call, &BluezQt::PendingCall::finished, this,
		[device](BluezQt::PendingCall* done) {
			if (done->error()) {
				qWarning() << "Bluetooth: pairing failed for"
						   << device->address() << done->errorText();
				return;
			}
			// A device the user chose to pair reconnects without asking.
			device->setTrusted(true);
			device->connectToDevice();
		});
	return true;
}

bool BluetoothService::Connect(const QString& address) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	device->connectToDevice();
	return true;
}

bool BluetoothService::Disconnect(const QString& address) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	device->disconnectFromDevice();
	return true;
}

bool BluetoothService::Forget(const QString& address) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device || !device->adapter()) {
		return false;
	}
	device->adapter()->removeDevice(device);
	return true;
}

bool BluetoothService::ReplyPairing(const QString& address, bool accept) {
	return agent_->reply(address, accept);
}

} // namespace pane::daemon
