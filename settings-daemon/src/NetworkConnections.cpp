// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/NetworkConnections.hpp"

#include "pane/daemon/ConnectionForm.hpp"

#include <NetworkManagerQt/AccessPoint>
#include <NetworkManagerQt/ActiveConnection>
#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/Device>
#include <NetworkManagerQt/IpConfig>
#include <NetworkManagerQt/Manager>
#include <NetworkManagerQt/Settings>
#include <NetworkManagerQt/WiredDevice>
#include <NetworkManagerQt/WirelessDevice>

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDebug>
#include <QTimer>

#include <algorithm>

#include <pwd.h>
#include <unistd.h>

namespace pane::daemon {
namespace {

constexpr int changedDelayMs = 300;

// The profile as NetworkManager keeps it, with every property, read
// straight from its D-Bus object (Settings.Connection GetSettings; the
// NetworkManagerQt parse keeps only the properties it knows).
std::optional<NMVariantMapMap> rawSettings(const QString& path) {
	// A plain method call: QDBusInterface would introspect the object first.
	const QDBusMessage call = QDBusMessage::createMethodCall(
		QStringLiteral("org.freedesktop.NetworkManager"), path,
		QStringLiteral("org.freedesktop.NetworkManager.Settings.Connection"),
		QStringLiteral("GetSettings"));
	const QDBusReply<NMVariantMapMap> reply = QDBusConnection::systemBus().call(call);
	if (!reply.isValid()) {
		qWarning() << "Network: reading the profile" << path
				   << "failed:" << reply.error().message();
		return std::nullopt;
	}
	return reply.value();
}

ConnectionForm::Target target() {
	ConnectionForm::Target result;
	result.dnsData = NetworkManager::checkVersion(1, 48, 0);
	return result;
}

QString login() {
	if (const passwd* entry = getpwuid(getuid())) {
		return QString::fromLocal8Bit(entry->pw_name);
	}
	return QString::fromLocal8Bit(qgetenv("USER"));
}

QString stateName(NetworkManager::ActiveConnection::State state) {
	switch (state) {
	case NetworkManager::ActiveConnection::Activated:
		return QStringLiteral("connected");
	case NetworkManager::ActiveConnection::Activating:
		return QStringLiteral("connecting");
	default:
		return {};
	}
}

NetworkManager::ActiveConnection::Ptr activeFor(const QString& uuid) {
	for (const NetworkManager::ActiveConnection::Ptr& active : NetworkManager::activeConnections()) {
		if (active->uuid() == uuid) {
			return active;
		}
	}
	return {};
}

QStringList addressTexts(const NetworkManager::IpConfig& config) {
	QStringList result;
	for (const NetworkManager::IpAddress& address : config.addresses()) {
		result.append(address.ip().toString() + QLatin1Char('/') +
			QString::number(address.prefixLength()));
	}
	return result;
}

QStringList nameserverTexts(const NetworkManager::IpConfig& config) {
	QStringList result;
	for (const QHostAddress& address : config.nameservers()) {
		result.append(address.toString());
	}
	return result;
}

QString securityText(const NetworkManager::AccessPoint::Ptr& ap) {
	using AP = NetworkManager::AccessPoint;
	const auto flags = ap->wpaFlags() | ap->rsnFlags();
	if (flags & (AP::KeyMgmt8021x | AP::KeyMgmtEapSuiteB192)) {
		return QStringLiteral("WPA Enterprise");
	}
	if (flags & AP::KeyMgmtSAE) {
		return (flags & AP::KeyMgmtPsk) ? QStringLiteral("WPA2/WPA3 Personal")
										: QStringLiteral("WPA3 Personal");
	}
	if (flags & AP::KeyMgmtPsk) {
		return ap->rsnFlags() ? QStringLiteral("WPA2 Personal") : QStringLiteral("WPA Personal");
	}
	if (flags & (AP::KeyMgmtOWE | AP::KeyMgmtOWETM)) {
		return QStringLiteral("Enhanced Open (OWE)");
	}
	if (ap->capabilities().testFlag(AP::Privacy)) {
		return QStringLiteral("WEP");
	}
	return QStringLiteral("None");
}

} // namespace

NetworkConnections::NetworkConnections(QObject* parent)
	: QObject{parent}, changedTimer_{new QTimer{this}} {
	changedTimer_->setSingleShot(true);
	changedTimer_->setInterval(changedDelayMs);
	connect(changedTimer_, &QTimer::timeout, this, &NetworkConnections::changed);
	auto* settings = NetworkManager::settingsNotifier();
	connect(settings, &NetworkManager::SettingsNotifier::connectionAdded, this,
		[this](const QString& path) {
			watchConnection(path);
			scheduleChanged();
		});
	connect(settings, &NetworkManager::SettingsNotifier::connectionRemoved, this,
		[this] { scheduleChanged(); });
	auto* notifier = NetworkManager::notifier();
	connect(notifier, &NetworkManager::Notifier::activeConnectionAdded, this,
		[this](const QString& path) {
			watchActive(path);
			scheduleChanged();
		});
	connect(notifier, &NetworkManager::Notifier::activeConnectionRemoved, this,
		[this] { scheduleChanged(); });
	connect(notifier, &NetworkManager::Notifier::serviceAppeared, this, [this] {
		watchAll();
		scheduleChanged();
	});
	connect(notifier, &NetworkManager::Notifier::serviceDisappeared, this,
		[this] { scheduleChanged(); });
	watchAll();
}

void NetworkConnections::watchAll() {
	for (const NetworkManager::Connection::Ptr& connection : NetworkManager::listConnections()) {
		watchConnection(connection->path());
	}
	for (const NetworkManager::ActiveConnection::Ptr& active : NetworkManager::activeConnections()) {
		watchActive(active->path());
	}
}

void NetworkConnections::watchConnection(const QString& path) {
	const NetworkManager::Connection::Ptr connection = NetworkManager::findConnection(path);
	if (!connection) {
		return;
	}
	// UniqueConnection: watchAll() runs again when NetworkManager returns.
	connect(connection.data(), &NetworkManager::Connection::updated, this,
		&NetworkConnections::scheduleChanged, Qt::UniqueConnection);
}

void NetworkConnections::watchActive(const QString& path) {
	const NetworkManager::ActiveConnection::Ptr active = NetworkManager::findActiveConnection(path);
	if (!active) {
		return;
	}
	connect(active.data(), &NetworkManager::ActiveConnection::stateChanged, this,
		&NetworkConnections::scheduleChanged, Qt::UniqueConnection);
}

void NetworkConnections::scheduleChanged() {
	if (!changedTimer_->isActive()) {
		changedTimer_->start();
	}
}

QList<QVariantMap> NetworkConnections::list() const {
	QHash<QString, QString> states;
	for (const NetworkManager::ActiveConnection::Ptr& active : NetworkManager::activeConnections()) {
		const QString state = stateName(active->state());
		if (!state.isEmpty()) {
			states.insert(active->uuid(), state);
		}
	}
	QList<QVariantMap> result;
	for (const NetworkManager::Connection::Ptr& connection : NetworkManager::listConnections()) {
		const NetworkManager::ConnectionSettings::Ptr settings = connection->settings();
		using Type = NetworkManager::ConnectionSettings;
		const auto type = settings->connectionType();
		// Loopback, bridges, bonds and the like are not network choices
		// the user makes.
		if (type == Type::Loopback || type == Type::Generic || type == Type::Bond ||
			type == Type::Bridge || type == Type::Team || type == Type::Vlan ||
			type == Type::Tun || type == Type::IpTunnel || !settings->master().isEmpty()) {
			continue;
		}
		const QVariantMap form = ConnectionForm::toForm(settings->toMap());
		result.append(QVariantMap{
			{QStringLiteral("uuid"), connection->uuid()},
			{QStringLiteral("name"), connection->name()},
			{QStringLiteral("type"), form.value(QStringLiteral("type"))},
			{QStringLiteral("ssid"), form.value(QStringLiteral("ssid")).toString()},
			{QStringLiteral("state"), states.value(connection->uuid())},
			{QStringLiteral("autoconnect"), settings->autoconnect()},
			{QStringLiteral("priority"), settings->autoconnectPriority()},
			{QStringLiteral("allUsers"), settings->permissions().isEmpty()},
		});
	}
	std::stable_sort(result.begin(), result.end(), [](const QVariantMap& a, const QVariantMap& b) {
		const bool aActive = !a.value(QStringLiteral("state")).toString().isEmpty();
		const bool bActive = !b.value(QStringLiteral("state")).toString().isEmpty();
		if (aActive != bActive) {
			return aActive;
		}
		return QString::compare(a.value(QStringLiteral("name")).toString(),
				   b.value(QStringLiteral("name")).toString(), Qt::CaseInsensitive) < 0;
	});
	return result;
}

QVariantMap NetworkConnections::form(const QString& uuid) const {
	const NetworkManager::Connection::Ptr connection = NetworkManager::findConnectionByUuid(uuid);
	if (!connection) {
		return {};
	}
	const auto settings = rawSettings(connection->path());
	return settings ? ConnectionForm::toForm(*settings) : QVariantMap{};
}

QVariantMap NetworkConnections::details(const QString& uuid) const {
	const NetworkManager::ActiveConnection::Ptr active = activeFor(uuid);
	if (!active) {
		return {};
	}
	QVariantMap result{
		{QStringLiteral("state"), stateName(active->state())},
		{QStringLiteral("ipv4Addresses"), addressTexts(active->ipV4Config())},
		{QStringLiteral("ipv4Gateway"), active->ipV4Config().gateway()},
		{QStringLiteral("ipv4Dns"), nameserverTexts(active->ipV4Config())},
		{QStringLiteral("ipv6Addresses"), addressTexts(active->ipV6Config())},
		{QStringLiteral("ipv6Gateway"), active->ipV6Config().gateway()},
		{QStringLiteral("ipv6Dns"), nameserverTexts(active->ipV6Config())},
	};
	const QStringList devices = active->devices();
	if (devices.isEmpty()) {
		return result;
	}
	const NetworkManager::Device::Ptr device = NetworkManager::findNetworkInterface(devices.first());
	if (!device) {
		return result;
	}
	result.insert(QStringLiteral("interface"), device->ipInterfaceName());
	if (const auto wired = device.objectCast<NetworkManager::WiredDevice>()) {
		result.insert(QStringLiteral("hwAddress"), wired->hardwareAddress());
		result.insert(QStringLiteral("bitrate"), wired->bitRate());
	}
	if (const auto wireless = device.objectCast<NetworkManager::WirelessDevice>()) {
		result.insert(QStringLiteral("hwAddress"), wireless->hardwareAddress());
		result.insert(QStringLiteral("bitrate"), wireless->bitRate());
		if (const NetworkManager::AccessPoint::Ptr ap = wireless->activeAccessPoint()) {
			result.insert(QStringLiteral("ssid"), ap->ssid());
			result.insert(QStringLiteral("bssid"), ap->hardwareAddress());
			result.insert(QStringLiteral("frequency"), ap->frequency());
			result.insert(QStringLiteral("strength"), ap->signalStrength());
			result.insert(QStringLiteral("security"), securityText(ap));
		}
	}
	return result;
}

QString NetworkConnections::update(const QString& uuid, const QVariantMap& form) {
	const NetworkManager::Connection::Ptr connection = NetworkManager::findConnectionByUuid(uuid);
	if (!connection) {
		return QStringLiteral("The connection no longer exists");
	}
	const auto settings = rawSettings(connection->path());
	if (!settings) {
		return QStringLiteral("The connection could not be read");
	}
	QString error;
	const auto applied = ConnectionForm::apply(*settings, form, login(), &error, target());
	if (!applied) {
		return error;
	}
	const QString path = connection->path();
	// A password that is never stored (flags 2) is not sent. Without a new
	// password, the stored ones are only read when they must move to
	// another storage (Applied::moveSecretsOf).
	const bool sendSecret = applied->secret && !(applied->secret->flags & 0x2);
	if (!sendSecret && applied->moveSecretsOf.isEmpty()) {
		sendUpdate(uuid, path, applied->settings);
		return {};
	}
	// An Update carrying a secret replaces every stored secret of the
	// profile (nm-settings-connection.c update_auth_cb), so the others are
	// read first and sent along. Agent-owned ones come from this
	// session's agent (the keyring), and NetworkManager hands them back to
	// it to store (SaveSecrets).
	const std::optional<ConnectionForm::Secret> secret =
		sendSecret ? applied->secret : std::nullopt;
	const QString secretSetting = secret ? secret->setting : applied->moveSecretsOf;
	// Secrets of a security type just left behind (a WPA password in a
	// profile now using WEP) are not sent back.
	const bool keepStored = !applied->securityChanged;
	auto* watcher = new QDBusPendingCallWatcher{connection->secrets(secretSetting), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, uuid, path, profile = applied->settings, secret, keepStored](
			QDBusPendingCallWatcher* call) {
			call->deleteLater();
			NMVariantMapMap merged = profile;
			const QDBusPendingReply<NMVariantMapMap> stored = *call;
			if (stored.isError()) {
				// No stored secrets at all also ends here; the typed one is
				// the only secret then.
				qInfo() << "Network: no stored secrets read for" << uuid << ":"
						<< stored.error().message();
			} else if (keepStored) {
				const NMVariantMapMap secrets = stored.value();
				for (auto it = secrets.cbegin(); it != secrets.cend(); ++it) {
					QVariantMap setting = merged.value(it.key());
					for (auto field = it.value().cbegin(); field != it.value().cend(); ++field) {
						setting.insert(field.key(), field.value());
					}
					merged.insert(it.key(), setting);
				}
			}
			if (secret) {
				QVariantMap setting = merged.value(secret->setting);
				setting.insert(secret->field, secret->value);
				merged.insert(secret->setting, setting);
			}
			sendUpdate(uuid, path, merged);
		});
	return {};
}

void NetworkConnections::sendUpdate(
	const QString& uuid, const QString& path, const NMVariantMapMap& settings) {
	const NetworkManager::Connection::Ptr connection = NetworkManager::findConnection(path);
	if (!connection) {
		emit updateFinished(uuid, QStringLiteral("The connection no longer exists"));
		return;
	}
	auto* watcher = new QDBusPendingCallWatcher{connection->update(settings), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, uuid](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			if (call->isError()) {
				qWarning() << "Network: saving the connection" << uuid
						   << "failed:" << call->error().name() << call->error().message();
				emit updateFinished(uuid, call->error().message());
				return;
			}
			qInfo() << "Network: saved the connection" << uuid;
			emit updateFinished(uuid, {});
		});
}

QVariantMap NetworkConnections::addWifi(
	const QVariantMap& form, const QString& deviceUni, const QString& accessPointPath) {
	const QString ssid = form.value(QStringLiteral("ssid")).toString();
	const auto result = [](const QString& uuid, const QString& error) {
		return QVariantMap{{QStringLiteral("uuid"), uuid}, {QStringLiteral("error"), error}};
	};
	if (deviceUni.isEmpty()) {
		return result({}, QStringLiteral("No Wi-Fi device"));
	}
	if (ssid.isEmpty()) {
		return result({}, QStringLiteral("The network name is missing"));
	}
	QString error;
	const auto applied =
		ConnectionForm::apply(ConnectionForm::newWifi(ssid), form, login(), &error, target());
	if (!applied) {
		return result({}, error);
	}
	NMVariantMapMap settings = applied->settings;
	if (applied->secret && !(applied->secret->flags & 0x2)) {
		QVariantMap setting = settings.value(applied->secret->setting);
		setting.insert(applied->secret->field, applied->secret->value);
		settings.insert(applied->secret->setting, setting);
	}
	const QString uuid =
		settings.value(QStringLiteral("connection")).value(QStringLiteral("uuid")).toString();
	auto* watcher = new QDBusPendingCallWatcher{
		NetworkManager::addAndActivateConnection(settings, deviceUni,
			accessPointPath.isEmpty() ? QStringLiteral("/") : accessPointPath),
		this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, uuid](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			if (call->isError()) {
				qWarning() << "Network: adding the connection" << uuid
						   << "failed:" << call->error().message();
				emit updateFinished(uuid, call->error().message());
				return;
			}
			emit updateFinished(uuid, {});
		});
	return result(uuid, {});
}

bool NetworkConnections::remove(const QString& uuid) {
	const NetworkManager::Connection::Ptr connection = NetworkManager::findConnectionByUuid(uuid);
	if (!connection) {
		return false;
	}
	auto* watcher = new QDBusPendingCallWatcher{connection->remove(), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, uuid](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			if (call->isError()) {
				qWarning() << "Network: deleting the connection" << uuid
						   << "failed:" << call->error().message();
				emit updateFinished(uuid, call->error().message());
			}
		});
	return true;
}

bool NetworkConnections::activate(const QString& uuid) {
	const NetworkManager::Connection::Ptr connection = NetworkManager::findConnectionByUuid(uuid);
	if (!connection) {
		return false;
	}
	// No device ("/"): NetworkManager picks one the profile fits.
	auto* watcher = new QDBusPendingCallWatcher{
		NetworkManager::activateConnection(connection->path(), QStringLiteral("/"),
			QStringLiteral("/")),
		this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[this, uuid](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			if (call->isError()) {
				qWarning() << "Network: activating" << uuid << "failed:" << call->error().message();
				emit updateFinished(uuid, call->error().message());
			}
		});
	return true;
}

bool NetworkConnections::deactivate(const QString& uuid) {
	const NetworkManager::ActiveConnection::Ptr active = activeFor(uuid);
	if (!active) {
		return false;
	}
	auto* watcher =
		new QDBusPendingCallWatcher{NetworkManager::deactivateConnection(active->path()), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[uuid](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			if (call->isError()) {
				qWarning() << "Network: deactivating" << uuid << "failed:" << call->error().message();
			}
		});
	return true;
}

void NetworkConnections::replySecret(const QString& uuid, const QDBusMessage& request) {
	const auto answer = [request](const QString& secret) {
		QDBusConnection::sessionBus().send(request.createReply(secret));
	};
	const NetworkManager::Connection::Ptr connection = NetworkManager::findConnectionByUuid(uuid);
	if (!connection) {
		answer({});
		return;
	}
	const QVariantMap form = this->form(uuid);
	const QString security = form.value(QStringLiteral("security")).toString();
	const QString setting = security == QStringLiteral("eap")
		? QStringLiteral("802-1x")
		: QStringLiteral("802-11-wireless-security");
	const QString field = security == QStringLiteral("eap") ? QStringLiteral("password")
		: security == QStringLiteral("wep")                 ? QStringLiteral("wep-key0")
															: QStringLiteral("psk");
	if (security != QStringLiteral("psk") && security != QStringLiteral("sae") &&
		security != QStringLiteral("wep") && security != QStringLiteral("eap")) {
		answer({});
		return;
	}
	auto* watcher = new QDBusPendingCallWatcher{connection->secrets(setting), this};
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[answer, setting, field](QDBusPendingCallWatcher* call) {
			call->deleteLater();
			const QDBusPendingReply<NMVariantMapMap> reply = *call;
			if (reply.isError()) {
				qInfo() << "Network: reading a saved password failed:" << reply.error().message();
				answer({});
				return;
			}
			answer(reply.value().value(setting).value(field).toString());
		});
}

} // namespace pane::daemon

// Compiled here rather than in AUTOMOC's mocs_compilation.cpp: there a
// moc of another header has already instantiated QList<QVariantMap>'s
// metatype, and NetworkManagerQt's Q_DECLARE_METATYPE(NMVariantMapList)
// would then redefine it.
#include "pane/daemon/moc_NetworkConnections.cpp"
