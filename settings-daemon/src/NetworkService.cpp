#include "pane/daemon/NetworkService.hpp"

#include "pane/daemon/NetworkOrder.hpp"
#include "pane/daemon/WifiSecretAgent.hpp"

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

#include <QDBusPendingCallWatcher>
#include <QDBusError>
#include <QDebug>
#include <QMetaEnum>
#include <QTimer>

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

constexpr int networksDelayMs = 300;

// Text shown in the Wi-Fi list for a failed activation.
QString failureText(NetworkManager::Device::StateChangeReason reason) {
	using Device = NetworkManager::Device;
	switch (reason) {
	case Device::NoSecretsReason:
		return QStringLiteral("Wrong or missing password");
	case Device::AuthSupplicantDisconnectReason:
	case Device::AuthSupplicantConfigFailedReason:
	case Device::AuthSupplicantFailedReason:
	case Device::AuthSupplicantTimeoutReason:
		return QStringLiteral("Could not authenticate with the network");
	case Device::ConfigFailedReason:
	case Device::ConfigUnavailableReason:
	case Device::ConfigExpiredReason:
	case Device::DhcpStartFailedReason:
	case Device::DhcpErrorReason:
	case Device::DhcpFailedReason:
		return QStringLiteral("Could not get an IP address");
	case Device::SsidNotFound:
		return QStringLiteral("Network not found");
	default:
		return QStringLiteral("Connection failed (%1)")
			.arg(QString::fromLatin1(QMetaEnum::fromType<Device::StateChangeReason>()
					.valueToKey(reason)));
	}
}

// Text shown for a NetworkManager D-Bus call that failed.
QString callFailureText(const QDBusError& error) {
	if (error.name().endsWith(QStringLiteral(".PermissionDenied")) ||
		error.type() == QDBusError::AccessDenied) {
		return QStringLiteral("Not authorized");
	}
	return error.message();
}

} // namespace

NetworkService::NetworkService(QObject* parent)
	: QObject{parent}, networksTimer_{new QTimer{this}},
	  secretAgent_{new WifiSecretAgent{this}} {
	connect(secretAgent_, &WifiSecretAgent::passwordRequested, this,
		&NetworkService::PasswordRequested);
	connect(secretAgent_, &WifiSecretAgent::passwordRequestEnded, this,
		&NetworkService::PasswordRequestEnded);
	networksTimer_->setSingleShot(true);
	networksTimer_->setInterval(networksDelayMs);
	connect(networksTimer_, &QTimer::timeout, this,
		&NetworkService::NetworksChanged);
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
	updateActiveNetwork();
	scheduleNetworksChanged();
}

void NetworkService::watchDevice() {
	auto* device = device_.data();
	const auto scheduleNetworks = [this] { scheduleNetworksChanged(); };
	connect(device, &NetworkManager::WirelessDevice::networkAppeared, this,
		scheduleNetworks);
	connect(device, &NetworkManager::WirelessDevice::networkDisappeared, this,
		scheduleNetworks);
	connect(device, &NetworkManager::WirelessDevice::activeAccessPointChanged,
		this, [this] {
			updateActiveNetwork();
			scheduleNetworksChanged();
		});
	connect(device, &NetworkManager::Device::stateChanged, this,
		[this](NetworkManager::Device::State newState,
			NetworkManager::Device::State,
			NetworkManager::Device::StateChangeReason reason) {
			handleDeviceState(newState, reason);
		});
	connect(device, &NetworkManager::Device::availableConnectionChanged, this,
		scheduleNetworks);
}

void NetworkService::scheduleNetworksChanged() {
	// Not restarted while running: a long scan still reports every
	// networksDelayMs instead of only after it ends.
	if (!networksTimer_->isActive()) {
		networksTimer_->start();
	}
}

void NetworkService::handleDeviceState(int newState, int reason) {
	using Device = NetworkManager::Device;
	if (newState >= Device::Preparing && newState <= Device::Activated) {
		if (const auto active = device_->activeConnection()) {
			if (const auto connection = active->connection()) {
				deviceSsid_ = ssidOf(connection);
			}
		}
	}
	if (newState == Device::Activated) {
		failures_.remove(deviceSsid_);
		if (const auto active = device_->activeConnection()) {
			if (const auto connection = active->connection()) {
				secretAgent_->connectionActivated(connection->path());
			}
		}
	} else if (newState == Device::Failed) {
		const auto why = static_cast<Device::StateChangeReason>(reason);
		qWarning() << "Network: activation of" << deviceSsid_ << "failed:" << why;
		if (!deviceSsid_.isEmpty()) {
			failures_.insert(deviceSsid_, failureText(why));
		}
	}
	updateActiveNetwork();
	scheduleNetworksChanged();
}

void NetworkService::updateActiveNetwork() {
	const QVariantMap current = GetActiveNetwork();
	if (current == lastActive_) {
		return;
	}
	lastActive_ = current;
	emit ActiveNetworkChanged();
	scheduleNetworksChanged();
}

void NetworkService::watchCall(
	const QDBusPendingCall& call, const QString& what, const QString& ssid) {
	auto* watcher = new QDBusPendingCallWatcher{call, this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, what, ssid](QDBusPendingCallWatcher* finished) {
			if (finished->isError()) {
				qWarning() << "Network:" << what
						   << "failed:" << finished->error().name()
						   << finished->error().message();
				if (!ssid.isEmpty()) {
					failures_.insert(ssid, callFailureText(finished->error()));
					scheduleNetworksChanged();
				}
			}
			finished->deleteLater();
		});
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
	if (!active) {
		return {};
	}
	const NetworkManager::AccessPoint::Ptr ap = device_->activeAccessPoint();
	const NetworkManager::Connection::Ptr connection = active->connection();
	QString ssid = connection ? ssidOf(connection) : QString{};
	if (ssid.isEmpty() && ap) {
		ssid = ap->ssid();
	}
	if (ssid.isEmpty()) {
		return {};
	}
	return QVariantMap{
		{QStringLiteral("ssid"), ssid},
		{QStringLiteral("strength"), ap ? ap->signalStrength() : 0},
		{QStringLiteral("state"), activeStateName(active->state())},
	};
}

QList<QVariantMap> NetworkService::GetNetworks() {
	QList<QVariantMap> result;
	if (!device_) {
		return result;
	}
	const QVariantMap activeNetwork = GetActiveNetwork();
	const QString activeSsid =
		activeNetwork.value(QStringLiteral("ssid")).toString();
	const QString activeState =
		activeNetwork.value(QStringLiteral("state")).toString();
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
			{QStringLiteral("state"),
				ssid == activeSsid && activeState != QStringLiteral("disconnected")
					? activeState
					: QString{}},
			{QStringLiteral("error"), failures_.value(ssid)},
		});
	}
	sortNetworks(result);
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
	failures_.remove(ssid);
	scheduleNetworksChanged();
	const QString saved = savedConnectionPath(ssid);
	if (!saved.isEmpty()) {
		watchCall(
			NetworkManager::activateConnection(saved, device_->uni(), apPath),
			QStringLiteral("activating saved connection for ") + ssid, ssid);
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
	watchCall(NetworkManager::addAndActivateConnection(
				  settings.toMap(), device_->uni(), apPath),
		QStringLiteral("adding connection for ") + ssid, ssid);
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
	watchCall(NetworkManager::deactivateConnection(active->path()),
		QStringLiteral("disconnecting"), QString{});
	return true;
}

QString NetworkService::GetPasswordRequest() {
	return secretAgent_->pendingSsid();
}

bool NetworkService::ProvidePassword(const QString& ssid, const QString& password) {
	return secretAgent_->providePassword(ssid, password);
}

bool NetworkService::CancelPasswordRequest(const QString& ssid) {
	return secretAgent_->cancelPassword(ssid);
}

} // namespace pane::daemon
