#include "pane/daemon/WifiSecretAgent.hpp"

#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Settings>

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDebug>

namespace pane::daemon {
namespace {

const QString securitySetting = QStringLiteral("802-11-wireless-security");
const QString wirelessSetting = QStringLiteral("802-11-wireless");

} // namespace

WifiSecretAgent::WifiSecretAgent(QObject* parent)
	: NetworkManager::SecretAgent{
		  QStringLiteral("org.pane.Settings.WifiSecretAgent"), parent} {}

QString WifiSecretAgent::pendingSsid() const {
	return pending_ ? pending_->ssid : QString{};
}

NMVariantMapMap WifiSecretAgent::GetSecrets(const NMVariantMapMap& connection,
	const QDBusObjectPath& connectionPath, const QString& settingName,
	const QStringList& hints, uint flags) {
	Q_UNUSED(hints)
	const QString keyMgmt =
		connection.value(securitySetting).value(QStringLiteral("key-mgmt")).toString();
	if (settingName != securitySetting ||
		(keyMgmt != QStringLiteral("wpa-psk") && keyMgmt != QStringLiteral("sae"))) {
		sendError(NoSecrets, QStringLiteral("Pane only asks for WPA-PSK/SAE passwords"));
		return {};
	}
	const bool mayAsk = (flags & (AllowInteraction | RequestNew)) != 0;
	if (!mayAsk) {
		// This agent keeps no secrets of its own.
		sendError(NoSecrets, QStringLiteral("No stored secrets and no interaction allowed"));
		return {};
	}
	if (pending_) {
		endPending(AgentCanceled, QStringLiteral("Replaced by a newer request"));
	}
	const QString ssid = QString::fromUtf8(
		connection.value(wirelessSetting).value(QStringLiteral("ssid")).toByteArray());
	setDelayedReply(true);
	pending_ = Pending{message(), connectionPath.path(), settingName, ssid};
	qInfo() << "Network: password requested for" << ssid
			<< ((flags & RequestNew) ? "(previous one rejected)" : "");
	emit passwordRequested(ssid);
	return {};
}

bool WifiSecretAgent::providePassword(const QString& ssid, const QString& password) {
	if (!pending_ || pending_->ssid != ssid || password.isEmpty()) {
		return false;
	}
	const NMVariantMapMap secrets{
		{pending_->settingName, QVariantMap{{QStringLiteral("psk"), password}}}};
	const QDBusMessage reply =
		pending_->message.createReply(QVariant::fromValue(secrets));
	if (!QDBusConnection::systemBus().send(reply)) {
		qWarning() << "Network: could not send the password to NetworkManager";
	}
	toStore_.insert(pending_->connectionPath, password);
	pending_.reset();
	emit passwordRequestEnded();
	return true;
}

bool WifiSecretAgent::cancelPassword(const QString& ssid) {
	if (!pending_ || pending_->ssid != ssid) {
		return false;
	}
	endPending(UserCanceled, QStringLiteral("User canceled the password request"));
	return true;
}

void WifiSecretAgent::endPending(Error error, const QString& explanation) {
	if (!pending_) {
		return;
	}
	sendError(error, explanation, pending_->message);
	pending_.reset();
	emit passwordRequestEnded();
}

void WifiSecretAgent::CancelGetSecrets(
	const QDBusObjectPath& connectionPath, const QString& settingName) {
	if (pending_ && pending_->connectionPath == connectionPath.path() &&
		pending_->settingName == settingName) {
		qInfo() << "Network: NetworkManager cancelled the password request";
		endPending(AgentCanceled, QStringLiteral("NetworkManager cancelled the request"));
	}
}

void WifiSecretAgent::SaveSecrets(
	const NMVariantMapMap& connection, const QDBusObjectPath& connectionPath) {
	// Nothing is stored by this agent; see the class comment.
	Q_UNUSED(connection)
	Q_UNUSED(connectionPath)
}

void WifiSecretAgent::DeleteSecrets(
	const NMVariantMapMap& connection, const QDBusObjectPath& connectionPath) {
	Q_UNUSED(connection)
	toStore_.remove(connectionPath.path());
}

void WifiSecretAgent::connectionActivated(const QString& connectionPath) {
	const auto it = toStore_.constFind(connectionPath);
	if (it == toStore_.constEnd()) {
		return;
	}
	const QString password = it.value();
	toStore_.erase(it);
	const NetworkManager::Connection::Ptr connection =
		NetworkManager::findConnection(connectionPath);
	if (!connection) {
		return;
	}
	NMVariantMapMap settings = connection->settings()->toMap();
	QVariantMap security = settings.value(securitySetting);
	security.insert(QStringLiteral("psk"), password);
	security.insert(QStringLiteral("psk-flags"), 0u);
	settings.insert(securitySetting, security);
	auto* watcher = new QDBusPendingCallWatcher{connection->update(settings), this};
	const QString name = connection->name();
	connect(watcher, &QDBusPendingCallWatcher::finished, this,
		[name](QDBusPendingCallWatcher* finished) {
			if (finished->isError()) {
				qWarning() << "Network: storing the password of" << name
						   << "failed:" << finished->error().name()
						   << finished->error().message();
			} else {
				qInfo() << "Network: stored the password of" << name;
			}
			finished->deleteLater();
		});
}

} // namespace pane::daemon

// Compiled here rather than in mocs_compilation.cpp: NetworkManagerQt
// declares metatypes (generictypes.h) that other moc output in that file
// instantiates first.
#include "pane/daemon/moc_WifiSecretAgent.cpp"
