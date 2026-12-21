// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/BluetoothService.hpp"

#include "pane/daemon/PairingAgent.hpp"

#include <BluezQt/Adapter>
#include <BluezQt/Battery>
#include <BluezQt/Device>
#include <BluezQt/InitManagerJob>
#include <BluezQt/Manager>
#include <BluezQt/PendingCall>

#include <QDebug>
#include <QTimer>

namespace pane::daemon {
namespace {

constexpr int devicesDelayMs = 300;

} // namespace

BluetoothService::BluetoothService(QObject* parent)
	: QObject{parent},
	  manager_{new BluezQt::Manager{this}},
	  agent_{new PairingAgent{this}},
	  devicesTimer_{new QTimer{this}} {
	devicesTimer_->setSingleShot(true);
	devicesTimer_->setInterval(devicesDelayMs);
	connect(devicesTimer_, &QTimer::timeout, this,
		&BluetoothService::DevicesChanged);
	connect(agent_, &PairingAgent::pairingRequested, this,
		&BluetoothService::PairingRequested);
	connect(agent_, &PairingAgent::pairingCancelled, this,
		&BluetoothService::PairingCancelled);
	// A device the user agreed to pair with is trusted, as Pair() does for
	// pairings Pane starts. Otherwise a device paired from its own side
	// stays untrusted and authorizeService refuses its services silently.
	connect(agent_, &PairingAgent::pairingAccepted, this, [this](const QString& address) {
		if (const BluezQt::DevicePtr device = manager_->deviceForAddress(address)) {
			device->setTrusted(true);
		}
	});
	connect(manager_, &BluezQt::Manager::operationalChanged, this,
		[this](bool operational) {
			// bluez-qt emits operationalChanged(true) each time it has loaded
			// BlueZ's objects: once during init() and again after bluetoothd
			// restarts (manager_p.cpp getManagedObjectsFinished). This is the
			// only place the agent is registered, so it is registered once
			// per BlueZ instance.
			if (operational) {
				registerAgent();
			} else {
				// Requests of the BlueZ instance that went away can no
				// longer be answered; their prompts must close.
				agent_->release();
			}
			emit AvailableChanged();
		});
	connect(manager_, &BluezQt::Manager::adapterAdded, this,
		[this](BluezQt::AdapterPtr added) {
			watchAdapter(added);
			emit AvailableChanged();
			emit PoweredChanged();
		});
	connect(manager_, &BluezQt::Manager::adapterRemoved, this, [this] {
		emit AvailableChanged();
		emit PoweredChanged();
		scheduleDevicesChanged();
	});
	connect(manager_, &BluezQt::Manager::deviceAdded, this,
		[this](BluezQt::DevicePtr added) {
			watchDevice(added);
			scheduleDevicesChanged();
		});
	connect(manager_, &BluezQt::Manager::deviceRemoved, this,
		[this] { scheduleDevicesChanged(); });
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
			for (const BluezQt::DevicePtr& each : manager_->devices()) {
				watchDevice(each);
			}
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
	connect(watched.data(), &BluezQt::Adapter::nameChanged, this,
		&BluetoothService::AdapterChanged);
	connect(watched.data(), &BluezQt::Adapter::discoverableChanged, this,
		&BluetoothService::AdapterChanged);
}

void BluetoothService::watchDevice(BluezQt::DevicePtr watched) {
	auto* device = watched.data();
	const auto schedule = [this] { scheduleDevicesChanged(); };
	connect(device, &BluezQt::Device::nameChanged, this, schedule);
	connect(device, &BluezQt::Device::friendlyNameChanged, this, schedule);
	connect(device, &BluezQt::Device::iconChanged, this, schedule);
	connect(device, &BluezQt::Device::pairedChanged, this, schedule);
	connect(device, &BluezQt::Device::connectedChanged, this, schedule);
	connect(device, &BluezQt::Device::trustedChanged, this, schedule);
	connect(device, &BluezQt::Device::blockedChanged, this, schedule);
	connect(device, &BluezQt::Device::typeChanged, this, schedule);
	const auto watchBattery = [this, schedule](BluezQt::BatteryPtr battery) {
		if (battery) {
			// Each batteryChanged brings a new Battery object.
			connect(battery.data(), &BluezQt::Battery::percentageChanged, this, schedule);
		}
		schedule();
	};
	connect(device, &BluezQt::Device::batteryChanged, this, watchBattery);
	if (watched->battery()) {
		connect(watched->battery().data(), &BluezQt::Battery::percentageChanged, this, schedule);
	}
}

void BluetoothService::scheduleDevicesChanged() {
	// Not restarted while running: discovery keeps adding devices, and
	// the list still updates every devicesDelayMs meanwhile.
	if (!devicesTimer_->isActive()) {
		devicesTimer_->start();
	}
}

void BluetoothService::watchCall(BluezQt::PendingCall* call, const QString& what,
	const QString& address, const QString& state) {
	setState(address, state);
	connect(call, &BluezQt::PendingCall::finished, this,
		[this, what, address](BluezQt::PendingCall* done) {
			setState(address, {});
			if (done->error()) {
				qWarning() << "Bluetooth:" << what
						   << "failed:" << done->errorText();
				errors_.insert(address, done->errorText());
				scheduleDevicesChanged();
			}
		});
}

void BluetoothService::setState(const QString& address, const QString& state) {
	if (states_.value(address) == state) {
		return;
	}
	if (state.isEmpty()) {
		states_.remove(address);
	} else {
		states_.insert(address, state);
		errors_.remove(address);
	}
	scheduleDevicesChanged();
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

QString BluetoothService::GetAdapterName() {
	const BluezQt::AdapterPtr current = adapter();
	return current ? current->name() : QString{};
}

bool BluetoothService::SetAdapterName(const QString& name) {
	const BluezQt::AdapterPtr current = adapter();
	if (!current) {
		return false;
	}
	// An empty Alias makes BlueZ use the system name again (BlueZ
	// org.bluez.Adapter1 Alias).
	watchCall(current->setName(name.trimmed()), QStringLiteral("renaming the adapter"), {}, {});
	return true;
}

bool BluetoothService::GetDiscoverable() {
	const BluezQt::AdapterPtr current = adapter();
	return current && current->isDiscoverable();
}

bool BluetoothService::SetDiscoverable(bool discoverable) {
	const BluezQt::AdapterPtr current = adapter();
	if (!current || (discoverable && !current->isPowered())) {
		return false;
	}
	watchCall(current->setDiscoverable(discoverable),
		QStringLiteral("changing discoverable"), {}, {});
	return true;
}

bool BluetoothService::SetTrusted(const QString& address, bool trusted) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	watchCall(device->setTrusted(trusted), QStringLiteral("changing trust of ") + address,
		address, {});
	return true;
}

bool BluetoothService::SetBlocked(const QString& address, bool blocked) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	watchCall(device->setBlocked(blocked), QStringLiteral("changing block of ") + address,
		address, {});
	return true;
}

bool BluetoothService::SetDeviceName(const QString& address, const QString& name) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	watchCall(device->setName(name.trimmed()), QStringLiteral("renaming ") + address, address, {});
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
			{QStringLiteral("state"), states_.value(device->address())},
			{QStringLiteral("error"), errors_.value(device->address())},
			{QStringLiteral("trusted"), device->isTrusted()},
			{QStringLiteral("blocked"), device->isBlocked()},
			{QStringLiteral("type"), BluezQt::Device::typeToString(device->type())},
			{QStringLiteral("battery"), device->battery() ? device->battery()->percentage() : -1},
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
	watchCall(call, QStringLiteral("pairing ") + address, address,
		QStringLiteral("pairing"));
	connect(call, &BluezQt::PendingCall::finished, this,
		[this, device](BluezQt::PendingCall* done) {
			if (done->error()) {
				return; // reported by watchCall
			}
			// A device the user chose to pair reconnects without asking.
			device->setTrusted(true);
			watchCall(device->connectToDevice(),
				QStringLiteral("connecting ") + device->address(),
				device->address(), QStringLiteral("connecting"));
		});
	return true;
}

bool BluetoothService::Connect(const QString& address) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	watchCall(device->connectToDevice(), QStringLiteral("connecting ") + address,
		address, QStringLiteral("connecting"));
	return true;
}

bool BluetoothService::Disconnect(const QString& address) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	watchCall(device->disconnectFromDevice(),
		QStringLiteral("disconnecting ") + address, address, {});
	return true;
}

bool BluetoothService::Forget(const QString& address) {
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device || !device->adapter()) {
		return false;
	}
	watchCall(device->adapter()->removeDevice(device),
		QStringLiteral("forgetting ") + address, address, {});
	return true;
}

bool BluetoothService::ReplyPairing(const QString& address, bool accept) {
	return agent_->reply(address, accept);
}

bool BluetoothService::ProvidePairingCode(const QString& address, const QString& code) {
	return agent_->provideCode(address, code);
}

bool BluetoothService::CancelPairing(const QString& address) {
	agent_->reply(address, false);
	const BluezQt::DevicePtr device = manager_->deviceForAddress(address);
	if (!device) {
		return false;
	}
	device->cancelPairing();
	return true;
}

void BluetoothService::registerAgent() {
	// BlueZ forgets agents when bluetoothd restarts, and BluezQt does not
	// register them again; this runs on every start of BlueZ.
	auto* registered = manager_->registerAgent(agent_);
	connect(registered, &BluezQt::PendingCall::finished, this,
		[this](BluezQt::PendingCall* done) {
			if (done->error()) {
				qWarning() << "Bluetooth: registering the pairing agent failed:"
						   << done->errorText();
				return;
			}
			auto* made = manager_->requestDefaultAgent(agent_);
			connect(made, &BluezQt::PendingCall::finished, this,
				[](BluezQt::PendingCall* result) {
					if (result->error()) {
						qWarning() << "Bluetooth: making the pairing agent default failed:"
								   << result->errorText();
					}
				});
		});
}

} // namespace pane::daemon
