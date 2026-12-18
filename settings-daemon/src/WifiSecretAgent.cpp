#include "pane/daemon/WifiSecretAgent.hpp"

#include "pane/daemon/WifiStoredSecrets.hpp"

#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Settings>

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDebug>

#include <qt6keychain/keychain.h>

namespace pane::daemon {
namespace {

const QString securitySetting = QStringLiteral("802-11-wireless-security");
const QString wirelessSetting = QStringLiteral("802-11-wireless");
const QString eapSetting = QStringLiteral("802-1x");

} // namespace

WifiSecretAgent::WifiSecretAgent(QObject* parent)
	: NetworkManager::SecretAgent{
		  QStringLiteral("org.pane.Settings.WifiSecretAgent"), parent} {}

QString WifiSecretAgent::pendingSsid() const {
	return pending_ && asking_ ? pending_->ssid : QString{};
}

NMVariantMapMap WifiSecretAgent::GetSecrets(const NMVariantMapMap& connection,
	const QDBusObjectPath& connectionPath, const QString& settingName,
	const QStringList& hints, uint flags) {
	Q_UNUSED(hints)
	const QString keyMgmt =
		connection.value(securitySetting).value(QStringLiteral("key-mgmt")).toString();
	const bool psk = settingName == securitySetting &&
		(keyMgmt == QStringLiteral("wpa-psk") || keyMgmt == QStringLiteral("sae"));
	const bool eap = settingName == eapSetting;
	if (!psk && !eap) {
		sendError(NoSecrets,
			QStringLiteral("Pane only handles WPA-PSK/SAE and 802.1X passwords"));
		return {};
	}
	if (pending_) {
		endPending(AgentCanceled, QStringLiteral("Replaced by a newer request"));
	}
	setDelayedReply(true);
	const QString ssid = QString::fromUtf8(
		connection.value(wirelessSetting).value(QStringLiteral("ssid")).toByteArray());
	pending_ = Pending{message(), connection, connectionPath.path(), settingName, ssid, flags,
		++requestSerial_};
	const bool requestNew = (flags & RequestNew) != 0;
	if (requestNew || !QKeychain::isAvailable()) {
		askOrFail();
		return {};
	}
	const QString uuid =
		connection.value(QStringLiteral("connection")).value(QStringLiteral("uuid")).toString();
	auto* job = new QKeychain::ReadPasswordJob{WifiStoredSecrets::service(), this};
	job->setKey(WifiStoredSecrets::key(uuid, settingName));
	const quint64 serial = pending_->serial;
	connect(job, &QKeychain::Job::finished, this, [this, job, serial] {
		if (!pending_ || pending_->serial != serial) {
			return; // cancelled or replaced while reading
		}
		if (job->error() != QKeychain::NoError) {
			qInfo() << "Network: no stored password for" << pending_->ssid << "in the keyring:"
					<< job->errorString();
		} else if (const auto secrets = WifiStoredSecrets::complete(
					   pending_->connection, pending_->settingName, job->textData(), false)) {
			qInfo() << "Network: using the password stored in the keyring for"
					<< pending_->ssid;
			const QDBusMessage reply =
				pending_->message.createReply(QVariant::fromValue(*secrets));
			if (!QDBusConnection::systemBus().send(reply)) {
				qWarning() << "Network: could not send the password to NetworkManager";
			}
			pending_.reset();
			return;
		} else {
			qInfo() << "Network: the keyring entry for" << pending_->ssid
					<< "does not hold the needed password";
		}
		askOrFail();
	});
	job->start();
	return {};
}

void WifiSecretAgent::askOrFail() {
	if (!pending_) {
		return;
	}
	const bool mayAsk = (pending_->flags & (AllowInteraction | RequestNew)) != 0;
	if (!mayAsk) {
		sendError(NoSecrets, QStringLiteral("No stored secrets and no interaction allowed"),
			pending_->message);
		pending_.reset();
		return;
	}
	asking_ = true;
	qInfo() << "Network: password requested for" << pending_->ssid
			<< ((pending_->flags & RequestNew) ? "(previous one rejected)" : "");
	emit passwordRequested(pending_->ssid);
}

bool WifiSecretAgent::providePassword(const QString& ssid, const QString& password) {
	if (!pending_ || !asking_ || pending_->ssid != ssid || password.isEmpty()) {
		return false;
	}
	const NMVariantMapMap secrets{{pending_->settingName,
		QVariantMap{{WifiStoredSecrets::passwordField(pending_->settingName), password}}}};
	const QDBusMessage reply =
		pending_->message.createReply(QVariant::fromValue(secrets));
	if (!QDBusConnection::systemBus().send(reply)) {
		qWarning() << "Network: could not send the password to NetworkManager";
	}
	toStore_.insert(pending_->connectionPath, Entered{pending_->settingName, password});
	pending_.reset();
	asking_ = false;
	emit passwordRequestEnded();
	return true;
}

bool WifiSecretAgent::cancelPassword(const QString& ssid) {
	if (!pending_ || !asking_ || pending_->ssid != ssid) {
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
	if (asking_) {
		asking_ = false;
		emit passwordRequestEnded();
	}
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
	const Entered entered = it.value();
	toStore_.erase(it);
	const NetworkManager::Connection::Ptr connection =
		NetworkManager::findConnection(connectionPath);
	if (!connection) {
		return;
	}
	NMVariantMapMap settings = connection->settings()->toMap();
	const QString field = WifiStoredSecrets::passwordField(entered.settingName);
	QVariantMap setting = settings.value(entered.settingName);
	setting.insert(field, entered.password);
	setting.insert(field + QStringLiteral("-flags"), 0u);
	settings.insert(entered.settingName, setting);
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
