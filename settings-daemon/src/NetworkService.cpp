#include "pane/daemon/NetworkService.hpp"

#include <NetworkManagerQt/AccessPoint>
#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Device>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/WirelessDevice>
#include <NetworkManagerQt/WirelessNetwork>
#include <NetworkManagerQt/WirelessSecuritySetting>
#include <NetworkManagerQt/WirelessSetting>

#include <QDebug>

namespace pane::daemon {
namespace {

QString activeStateName(NetworkManager::ActiveConnection::State state) {
	switch (state) {
	case NetworkManager::ActiveConnection::Activated:
		return QStringLiteral("connected");
	case NetworkManager::ActiveConnection::Activating:
		return QStringLiteral("connecting");
	default:
		return QStringLiteral("disconnected");
	}
}

bool isSecured(const NetworkManager::AccessPoint::Ptr& ap) {
	if (!ap) {
		return false;
	}
	return ap->capabilities().testFlag(NetworkManager::AccessPoint::Privacy) ||
		ap->wpaFlags() != 0 || ap->rsnFlags() != 0;
}

QString ssidOf(const NetworkManager::Connection::Ptr& connection) {
	const auto wireless =
		connection->settings()
			->setting(NetworkManager::Setting::Wireless)
			.dynamicCast<NetworkManager::WirelessSetting>();
	return wireless ? QString::fromUtf8(wireless->ssid()) : QString{};
}

} // namespace

NetworkService::NetworkService(QObject* parent) : QObject{parent} {
	auto* notifier = NetworkManager::notifier();
	connect(notifier, &NetworkManager::Notifier::wirelessEnabledChanged, this,
		[this] {
			emit WifiEnabledChanged();
			emit WifiAvailableChanged();
		});
	connect(notifier,
		&NetworkManager::Notifier::wirelessHardwareEnabledChanged, this,
		[this] { emit WifiAvailableChanged(); });
	connect(notifier, &NetworkManager::Notifier::deviceAdded, this,
		[this] { attachDevice(); });
	connect(notifier, &NetworkManager::Notifier::deviceRemoved, this,
		[this] { attachDevice(); });
	attachDevice();
}

void NetworkService::attachDevice() {
	NetworkManager::WirelessDevice::Ptr found;
	for (const NetworkManager::Device::Ptr& device :
		NetworkManager::networkInterfaces()) {
		if (device->type() == NetworkManager::Device::Wifi) {
			found = device.objectCast<NetworkManager::WirelessDevice>();
			break;
		}
	}
	if (found == device_ ||
		(found && device_ && found->uni() == device_->uni())) {
		return;
	}
	if (device_) {
		disconnect(device_.data(), nullptr, this, nullptr);
	}
	device_ = found;
	if (device_) {
		qInfo() << "Network: managing Wi-Fi device" << device_->interfaceName();
		watchDevice();
	} else {
		qInfo() << "Network: no Wi-Fi device";
	}
	emit WifiAvailableChanged();
	emit ActiveNetworkChanged();
	emit NetworksChanged();
}

void NetworkService::watchDevice() {
	auto* device = device_.data();
	connect(device, &NetworkManager::WirelessDevice::networkAppeared, this,
		&NetworkService::NetworksChanged);
	connect(device, &NetworkManager::WirelessDevice::networkDisappeared, this,
		&NetworkService::NetworksChanged);
	connect(device, &NetworkManager::WirelessDevice::activeAccessPointChanged,
		this, [this] {
			emit ActiveNetworkChanged();
			emit NetworksChanged();
		});
	connect(device, &NetworkManager::Device::stateChanged, this,
		[this] { emit ActiveNetworkChanged(); });
	connect(device, &NetworkManager::Device::availableConnectionChanged, this,
		&NetworkService::NetworksChanged);
}

bool NetworkService::GetWifiAvailable() {
	return device_ && NetworkManager::isWirelessHardwareEnabled();
}

bool NetworkService::GetWifiEnabled() {
	return NetworkManager::isWirelessEnabled();
}

bool NetworkService::SetWifiEnabled(bool enabled) {
	if (!device_) {
		return false;
	}
	NetworkManager::setWirelessEnabled(enabled);
	return true;
}

QVariantMap NetworkService::GetActiveNetwork() {
	if (!device_) {
		return {};
	}
	const NetworkManager::ActiveConnection::Ptr active =
		device_->activeConnection();
	const NetworkManager::AccessPoint::Ptr ap = device_->activeAccessPoint();
	if (!active || !ap) {
		return {};
	}
	return QVariantMap{
		{QStringLiteral("ssid"), ap->ssid()},
		{QStringLiteral("strength"), ap->signalStrength()},
		{QStringLiteral("state"), activeStateName(active->state())},
	};
}

QList<QVariantMap> NetworkService::GetNetworks() {
	QList<QVariantMap> result;
	if (!device_) {
		return result;
	}
	const NetworkManager::AccessPoint::Ptr activeAp =
		device_->activeAccessPoint();
	const QString activeSsid = activeAp ? activeAp->ssid() : QString{};
	for (const NetworkManager::WirelessNetwork::Ptr& network :
		device_->networks()) {
		const QString ssid = network->ssid();
		if (ssid.isEmpty()) {
			continue; // hidden network
		}
		result.append(QVariantMap{
			{QStringLiteral("ssid"), ssid},
			{QStringLiteral("strength"), network->signalStrength()},
			{QStringLiteral("secured"),
				isSecured(network->referenceAccessPoint())},
			{QStringLiteral("known"), !savedConnectionPath(ssid).isEmpty()},
			{QStringLiteral("active"), ssid == activeSsid},
		});
	}
	return result;
}

bool NetworkService::RequestScan() {
	if (!device_) {
		return false;
	}
	device_->requestScan();
	return true;
}

QString NetworkService::savedConnectionPath(const QString& ssid) const {
	if (!device_) {
		return {};
	}
	for (const NetworkManager::Connection::Ptr& connection :
		device_->availableConnections()) {
		if (ssidOf(connection) == ssid) {
			return connection->path();
		}
	}
	return {};
}

bool NetworkService::Connect(const QString& ssid, const QString& password) {
	if (!device_) {
		return false;
	}
	const NetworkManager::WirelessNetwork::Ptr network =
		device_->findNetwork(ssid);
	if (!network) {
		qWarning() << "Network: SSID not visible:" << ssid;
		return false;
	}
	const NetworkManager::AccessPoint::Ptr ap = network->referenceAccessPoint();
	const QString apPath = ap ? ap->uni() : QString{};
	const QString saved = savedConnectionPath(ssid);
	if (!saved.isEmpty()) {
		NetworkManager::activateConnection(saved, device_->uni(), apPath);
		return true;
	}
	NetworkManager::ConnectionSettings settings{
		NetworkManager::ConnectionSettings::Wireless};
	settings.setId(ssid);
	settings.setUuid(NetworkManager::ConnectionSettings::createNewUuid());
	const auto wireless =
		settings.setting(NetworkManager::Setting::Wireless)
			.dynamicCast<NetworkManager::WirelessSetting>();
	wireless->setInitialized(true);
	wireless->setSsid(ssid.toUtf8());
	wireless->setMode(NetworkManager::WirelessSetting::Infrastructure);
	if (isSecured(ap)) {
		if (password.isEmpty()) {
			return false;
		}
		const auto security =
			settings.setting(NetworkManager::Setting::WirelessSecurity)
				.dynamicCast<NetworkManager::WirelessSecuritySetting>();
		security->setInitialized(true);
		// WPA3-only access points advertise SAE without PSK in RSN.
		const auto rsn = ap->rsnFlags();
		const bool saeOnly =
			rsn.testFlag(NetworkManager::AccessPoint::KeyMgmtSAE) &&
			!rsn.testFlag(NetworkManager::AccessPoint::KeyMgmtPsk);
		security->setKeyMgmt(saeOnly
				? NetworkManager::WirelessSecuritySetting::SAE
				: NetworkManager::WirelessSecuritySetting::WpaPsk);
		security->setPsk(password);
	}
	NetworkManager::addAndActivateConnection(
		settings.toMap(), device_->uni(), apPath);
	return true;
}

bool NetworkService::Disconnect() {
	if (!device_) {
		return false;
	}
	const NetworkManager::ActiveConnection::Ptr active =
		device_->activeConnection();
	if (!active) {
		return false;
	}
	NetworkManager::deactivateConnection(active->path());
	return true;
}

} // namespace pane::daemon
