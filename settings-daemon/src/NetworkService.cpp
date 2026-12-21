// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/NetworkService.hpp"

#include "pane/daemon/NetworkConnections.hpp"
#include "pane/daemon/NetworkOrder.hpp"
#include "pane/daemon/WifiScanner.hpp"
#include "pane/daemon/WifiSecretAgent.hpp"

#include <NetworkManagerQt/AccessPoint>
#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Device>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/Settings>
#include <NetworkManagerQt/Utils>
#include <NetworkManagerQt/WirelessDevice>
#include <NetworkManagerQt/WirelessNetwork>
#include <NetworkManagerQt/WirelessSecuritySetting>
#include <NetworkManagerQt/WirelessSetting>

#include <QDBusPendingCallWatcher>
#include <QDBusError>
#include <QDebug>
#include <QMetaEnum>
#include <QRegularExpression>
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

// Security a new connection to ap would use, chosen as plasma-nm does
// (libs/handler.cpp addAndActivateConnection: findBestWirelessSecurity).
NetworkManager::WirelessSecurityType securityOf(
	const NetworkManager::WirelessDevice::Ptr& device,
	const NetworkManager::AccessPoint::Ptr& ap) {
	if (!device || !ap) {
		return NetworkManager::UnknownSecurity;
	}
	const auto best = NetworkManager::findBestWirelessSecurity(device->wirelessCapabilities(),
		true, ap->mode() == NetworkManager::AccessPoint::Adhoc, ap->capabilities(),
		ap->wpaFlags(), ap->rsnFlags());
	if (best != NetworkManager::UnknownSecurity || !isSecured(ap)) {
		return best;
	}
	// findBestWirelessSecurity finds no type for some secured access
	// points (key management or ciphers it does not list, or a driver
	// that reports no capabilities). Joining one as an open network always
	// fails, so it is judged from the flags it advertises instead.
	using AP = NetworkManager::AccessPoint;
	const auto flags = ap->wpaFlags() | ap->rsnFlags();
	if (flags & (AP::KeyMgmt8021x | AP::KeyMgmtEapSuiteB192)) {
		return NetworkManager::Wpa2Eap;
	}
	if (!(flags & AP::KeyMgmtPsk)) {
		if (flags & (AP::KeyMgmtOWE | AP::KeyMgmtOWETM)) {
			return NetworkManager::OWE;
		}
		if (flags & AP::KeyMgmtSAE) {
			return NetworkManager::SAE;
		}
	}
	if (flags != 0) {
		return NetworkManager::Wpa2Psk;
	}
	return NetworkManager::StaticWep; // Privacy without WPA: WEP
}

// WEP key format NetworkManager expects: 5 or 13 characters, or 10 or 26
// hex digits, are a key; anything else is a passphrase it hashes.
NetworkManager::WirelessSecuritySetting::WepKeyType wepKeyType(const QString& key) {
	static const QRegularExpression hex{QStringLiteral("^([0-9a-fA-F]{10}|[0-9a-fA-F]{26})$")};
	// NetworkManager counts bytes.
	const auto bytes = key.toUtf8().size();
	return bytes == 5 || bytes == 13 || hex.match(key).hasMatch()
		? NetworkManager::WirelessSecuritySetting::Hex
		: NetworkManager::WirelessSecuritySetting::Passphrase;
}

// Whether the network list shows a lock. OWE encrypts without a password,
// and plasma-nm shows it as open (networkmodelitem.cpp: isOpen).
bool showsLock(NetworkManager::WirelessSecurityType type) {
	return type != NetworkManager::NoneSecurity && type != NetworkManager::OWE &&
		type != NetworkManager::UnknownSecurity;
}

// 802.1X networks need settings (EAP method, identity, certificates) that
// the quick panel cannot collect.
bool isEnterprise(NetworkManager::WirelessSecurityType type) {
	return type == NetworkManager::Leap || type == NetworkManager::DynamicWep ||
		type == NetworkManager::WpaEap || type == NetworkManager::Wpa2Eap ||
		type == NetworkManager::Wpa3SuiteB192;
}

bool needsPassword(NetworkManager::WirelessSecurityType type) {
	return type == NetworkManager::StaticWep || type == NetworkManager::WpaPsk ||
		type == NetworkManager::Wpa2Psk || type == NetworkManager::SAE;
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
	  secretAgent_{new WifiSecretAgent{this}}, scanner_{new WifiScanner{this}},
	  connections_{new NetworkConnections{this}} {
	connect(scanner_, &WifiScanner::scanningChanged, this, &NetworkService::ScanningChanged);
	connect(connections_, &NetworkConnections::changed, this, [this] {
		emit ConnectionsChanged();
		// A profile added, deleted or renamed changes "known" in the list.
		scheduleNetworksChanged();
	});
	connect(connections_, &NetworkConnections::updateFinished, this,
		&NetworkService::ConnectionUpdateFinished);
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
	// After NetworkManager restarts, its old device objects are dead even
	// when the new ones reuse their paths.
	connect(notifier, &NetworkManager::Notifier::serviceDisappeared, this, [this] {
		// The old NetworkManager's secret requests will never be cancelled
		// by it; without this they would hold back the new one's requests.
		secretAgent_->reset();
		if (device_) {
			disconnect(device_.data(), nullptr, this, nullptr);
			for (const NetworkManager::WirelessNetwork::Ptr& network : device_->networks()) {
				disconnect(network.data(), nullptr, this, nullptr);
			}
			device_.reset();
		}
		scanner_->setDevice({});
		emit WifiAvailableChanged();
		updateActiveNetwork();
		scheduleNetworksChanged();
	});
	connect(notifier, &NetworkManager::Notifier::serviceAppeared, this,
		[this] { attachDevice(); });
	// NetworkManager::notifier() above already read NetworkManager's state
	// synchronously (networkmanager-qt manager.cpp init()), so the device
	// list is cached here and attaching needs no further round trip.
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
	if (found == device_) {
		return;
	}
	if (device_) {
		disconnect(device_.data(), nullptr, this, nullptr);
		// Otherwise a device that comes back would get a second
		// connection per network.
		for (const NetworkManager::WirelessNetwork::Ptr& network : device_->networks()) {
			disconnect(network.data(), nullptr, this, nullptr);
		}
	}
	device_ = found;
	scanner_->setDevice(device_);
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
		[this](const QString& ssid) {
			watchNetwork(device_ ? device_->findNetwork(ssid) : nullptr);
			scheduleNetworksChanged();
		});
	for (const NetworkManager::WirelessNetwork::Ptr& network : device_->networks()) {
		watchNetwork(network);
	}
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

void NetworkService::watchNetwork(const NetworkManager::WirelessNetwork::Ptr& network) {
	if (!network) {
		return;
	}
	// Strength shown in the list and in the top bar icon.
	connect(network.data(), &NetworkManager::WirelessNetwork::signalStrengthChanged, this,
		[this] {
			updateActiveNetwork();
			scheduleNetworksChanged();
		});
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
				deviceConnectionPath_ = connection->path();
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
		secretAgent_->connectionFailed(deviceConnectionPath_);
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
		const auto security = securityOf(device_, network->referenceAccessPoint());
		const QString saved = savedConnectionUuid(ssid);
		result.append(QVariantMap{
			{QStringLiteral("ssid"), ssid},
			{QStringLiteral("strength"), network->signalStrength()},
			{QStringLiteral("secured"), showsLock(security)},
			{QStringLiteral("needsPassword"), needsPassword(security)},
			// Which password rule the panel checks (plasma-nm PasswordField.qml).
			{QStringLiteral("passwordKind"),
				security == NetworkManager::StaticWep ? QStringLiteral("wep")
					: security == NetworkManager::SAE ? QStringLiteral("sae")
					: needsPassword(security)       ? QStringLiteral("psk")
													: QString{}},
			{QStringLiteral("enterprise"), isEnterprise(security)},
			{QStringLiteral("known"), !saved.isEmpty()},
			// The saved profile, for Forget.
			{QStringLiteral("uuid"), saved},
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
	scanner_->requestScan();
	return true;
}

bool NetworkService::GetScanning() {
	return scanner_->scanning();
}

QString NetworkService::savedConnectionUuid(const QString& ssid) const {
	if (!device_) {
		return {};
	}
	for (const NetworkManager::Connection::Ptr& connection :
		device_->availableConnections()) {
		if (ssidOf(connection) == ssid) {
			return connection->uuid();
		}
	}
	return {};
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
	const auto type = securityOf(device_, ap);
	if (isEnterprise(type)) {
		// plasma-nm opens its connection editor here; Pane has none yet.
		// Nothing was tried, so no failure is recorded; the panel tells
		// the user instead (WifiPage.qml).
		return false;
	}
	if (type != NetworkManager::NoneSecurity && type != NetworkManager::UnknownSecurity) {
		const auto security =
			settings.setting(NetworkManager::Setting::WirelessSecurity)
				.dynamicCast<NetworkManager::WirelessSecuritySetting>();
		security->setInitialized(true);
		wireless->setSecurity(QStringLiteral("802-11-wireless-security"));
		if (type == NetworkManager::OWE) {
			security->setKeyMgmt(NetworkManager::WirelessSecuritySetting::OWE);
		} else {
			if (password.isEmpty()) {
				return false;
			}
			if (type == NetworkManager::StaticWep) {
				security->setKeyMgmt(NetworkManager::WirelessSecuritySetting::Wep);
				security->setWepKeyType(wepKeyType(password));
				security->setWepKey0(password);
			} else {
				// findBestWirelessSecurity prefers SAE also for WPA2/WPA3
				// transition networks. NetworkManager's "wpa-psk" covers
				// both there and also works with drivers without SAE, so
				// "sae" is kept for WPA3-only networks.
				const bool pskOffered =
					((ap->wpaFlags() | ap->rsnFlags()) & NetworkManager::AccessPoint::KeyMgmtPsk) != 0;
				security->setKeyMgmt(ap->mode() == NetworkManager::AccessPoint::Adhoc
						? NetworkManager::WirelessSecuritySetting::WpaNone
						: type == NetworkManager::SAE && !pskOffered
						? NetworkManager::WirelessSecuritySetting::SAE
						: NetworkManager::WirelessSecuritySetting::WpaPsk);
				security->setPsk(password);
			}
		}
	}
	watchCall(NetworkManager::addAndActivateConnection(
				  settings.toMap(), device_->uni(), apPath),
		QStringLiteral("adding connection for ") + ssid, ssid);
	return true;
}

bool NetworkService::ConnectHidden(
	const QString& ssid, const QString& security, const QString& password) {
	if (!device_ || ssid.isEmpty() || ssid.toUtf8().size() > 32) {
		return false;
	}
	static const QStringList securities{QStringLiteral("none"), QStringLiteral("psk"),
		QStringLiteral("sae"), QStringLiteral("wep")};
	if (!securities.contains(security)) {
		return false;
	}
	const bool open = security == QStringLiteral("none");
	if (!open && password.isEmpty()) {
		return false;
	}
	failures_.remove(ssid);
	scheduleNetworksChanged();
	// No access point path ("/"): NetworkManager probe-scans for the SSID
	// itself, which a network that does not broadcast its name needs.
	// A profile saved for the SSID is reused. availableConnections() lists
	// only profiles whose network is visible or marked hidden, so every
	// saved profile is searched; one not marked hidden is marked first,
	// otherwise NetworkManager would not probe for it.
	for (const NetworkManager::Connection::Ptr& connection : NetworkManager::listConnections()) {
		const auto wirelessSetting = connection->settings()
										 ->setting(NetworkManager::Setting::Wireless)
										 .dynamicCast<NetworkManager::WirelessSetting>();
		if (!wirelessSetting || QString::fromUtf8(wirelessSetting->ssid()) != ssid) {
			continue;
		}
		const QString path = connection->path();
		const QString deviceUni = device_->uni();
		const auto activate = [this, path, deviceUni, ssid] {
			watchCall(NetworkManager::activateConnection(path, deviceUni, QStringLiteral("/")),
				QStringLiteral("activating saved hidden connection for ") + ssid, ssid);
		};
		if (wirelessSetting->hidden()) {
			activate();
			return true;
		}
		// Carries no secrets, so NetworkManager keeps the stored ones.
		NMVariantMapMap changed = connection->settings()->toMap();
		QVariantMap wirelessMap = changed.value(QStringLiteral("802-11-wireless"));
		wirelessMap.insert(QStringLiteral("hidden"), true);
		changed.insert(QStringLiteral("802-11-wireless"), wirelessMap);
		auto* watcher = new QDBusPendingCallWatcher{connection->update(changed), this};
		connect(watcher, &QDBusPendingCallWatcher::finished, this,
			[activate, ssid](QDBusPendingCallWatcher* finished) {
				finished->deleteLater();
				if (finished->isError()) {
					qWarning() << "Network: marking" << ssid << "hidden failed:"
							   << finished->error().message();
				}
				activate();
			});
		return true;
	}
	NetworkManager::ConnectionSettings settings{NetworkManager::ConnectionSettings::Wireless};
	settings.setId(ssid);
	settings.setUuid(NetworkManager::ConnectionSettings::createNewUuid());
	const auto wireless = settings.setting(NetworkManager::Setting::Wireless)
							  .dynamicCast<NetworkManager::WirelessSetting>();
	wireless->setInitialized(true);
	wireless->setSsid(ssid.toUtf8());
	wireless->setMode(NetworkManager::WirelessSetting::Infrastructure);
	wireless->setHidden(true);
	if (!open) {
		const auto secret = settings.setting(NetworkManager::Setting::WirelessSecurity)
								.dynamicCast<NetworkManager::WirelessSecuritySetting>();
		secret->setInitialized(true);
		wireless->setSecurity(QStringLiteral("802-11-wireless-security"));
		if (security == QStringLiteral("wep")) {
			secret->setKeyMgmt(NetworkManager::WirelessSecuritySetting::Wep);
			secret->setWepKeyType(wepKeyType(password));
			secret->setWepKey0(password);
		} else if (security == QStringLiteral("sae")) {
			secret->setKeyMgmt(NetworkManager::WirelessSecuritySetting::SAE);
			secret->setPsk(password);
		} else {
			secret->setKeyMgmt(NetworkManager::WirelessSecuritySetting::WpaPsk);
			secret->setPsk(password);
		}
	}
	watchCall(NetworkManager::addAndActivateConnection(
				  settings.toMap(), device_->uni(), QStringLiteral("/")),
		QStringLiteral("adding hidden connection for ") + ssid, ssid);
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

QList<QVariantMap> NetworkService::GetConnections() {
	return connections_->list();
}

QVariantMap NetworkService::GetConnectionSettings(const QString& uuid) {
	return connections_->form(uuid);
}

QVariantMap NetworkService::GetConnectionDetails(const QString& uuid) {
	return connections_->details(uuid);
}

QString NetworkService::UpdateConnection(const QString& uuid, const QVariantMap& form) {
	return connections_->update(uuid, form);
}

QVariantMap NetworkService::AddWifiConnection(const QVariantMap& form) {
	QString apPath;
	if (device_) {
		const auto network = device_->findNetwork(form.value(QStringLiteral("ssid")).toString());
		if (network && network->referenceAccessPoint()) {
			apPath = network->referenceAccessPoint()->uni();
		}
	}
	return connections_->addWifi(form, device_ ? device_->uni() : QString{}, apPath);
}

bool NetworkService::ForgetConnection(const QString& uuid) {
	return connections_->remove(uuid);
}

bool NetworkService::ActivateConnection(const QString& uuid) {
	return connections_->activate(uuid);
}

bool NetworkService::DeactivateConnection(const QString& uuid) {
	return connections_->deactivate(uuid);
}

QString NetworkService::GetConnectionSecret(const QString& uuid) {
	// NetworkManager answers asynchronously (and may ask this session's
	// agent, which reads the keyring), so the D-Bus reply is sent later.
	setDelayedReply(true);
	connections_->replySecret(uuid, message());
	return {};
}

} // namespace pane::daemon

// Compiled here rather than in AUTOMOC's mocs_compilation.cpp: there a
// moc of another header has already instantiated QList<QVariantMap>'s
// metatype, and NetworkManagerQt's Q_DECLARE_METATYPE(NMVariantMapList)
// would then redefine it.
#include "pane/daemon/moc_NetworkService.cpp"
