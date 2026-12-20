#include "pane/daemon/WifiSecretAgent.hpp"

#include "pane/daemon/WifiStoredSecrets.hpp"

#include <NetworkManagerQt/Connection>
#include <NetworkManagerQt/ConnectionSettings>
#include <NetworkManagerQt/Setting>
#include <NetworkManagerQt/Settings>

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

#include <qt6keychain/keychain.h>

namespace pane::daemon {
namespace {

const QString wirelessSetting = QStringLiteral("802-11-wireless");
const QString connectionSetting = QStringLiteral("connection");

// How long a keyring read may take before the user is asked instead. A
// locked KWallet shows its own unlock prompt meanwhile.
constexpr int keyringTimeoutMs = 15000;

// Whether QtKeychain uses its KWallet backend (main.cpp makes it the
// default; QTKEYCHAIN_BACKEND is read by keychain_unix.cpp).
bool usesKWallet() {
	const QByteArray backend = qgetenv("QTKEYCHAIN_BACKEND");
	return backend == "kwallet4" || backend == "kwallet5" || backend == "kwallet6";
}

// Gives up on a keyring job that has not finished. QtKeychain runs one
// job at a time, so a job that never finishes holds back every later one;
// deleting it lets the next one start (keychain.cpp jobDestroyed). That is
// only safe with KWallet, whose D-Bus calls belong to the job and die
// with it. libsecret and gnome-keyring keep a raw pointer to the job in
// their callbacks (libsecret.cpp on_password_lookup), so deleting it would
// crash when the keyring answers later; there the job is left running and
// its result is ignored by the caller.
void abandonKeyringJob(QKeychain::Job* job) {
	if (job && usesKWallet()) {
		job->deleteLater();
	}
}

QString uuidOf(const NMVariantMapMap& connection) {
	return connection.value(connectionSetting).value(QStringLiteral("uuid")).toString();
}

} // namespace

WifiSecretAgent::WifiSecretAgent(QObject* parent)
	: NetworkManager::SecretAgent{
		  QStringLiteral("org.pane.Settings.WifiSecretAgent"), parent},
	  keyringTimeout_{new QTimer{this}} {
	keyringTimeout_->setSingleShot(true);
	keyringTimeout_->setInterval(keyringTimeoutMs);
	connect(keyringTimeout_, &QTimer::timeout, this, [this] {
		if (current_ && askedField_.isEmpty()) {
			qWarning() << "Network: the keyring did not answer for" << current_->ssid;
			// Its finished() is ignored from here on (serial check).
			abandonKeyringJob(keyringRead_);
			askOrFail();
		}
	});
}

QString WifiSecretAgent::pendingSsid() const {
	return current_ && !askedField_.isEmpty() ? current_->ssid : QString{};
}

NMVariantMapMap WifiSecretAgent::GetSecrets(const NMVariantMapMap& connection,
	const QDBusObjectPath& connectionPath, const QString& settingName,
	const QStringList& hints, uint flags) {
	// Every answer, errors included, is sent later on message(); without
	// this QtDBus would also send the empty return value as a reply.
	setDelayedReply(true);
	if (connection.value(connectionSetting).value(QStringLiteral("type")).toString() !=
		wirelessSetting) {
		sendError(NoSecrets, QStringLiteral("Pane only handles Wi-Fi secrets"));
		return {};
	}
	const QString ssid = QString::fromUtf8(
		connection.value(wirelessSetting).value(QStringLiteral("ssid")).toByteArray());
	// NetworkManager does not cancel a request whose own D-Bus call timed
	// out before asking again. An older request for the same setting is
	// one NetworkManager no longer waits for, so it is ended here instead
	// of holding the new one back in the queue.
	dropRequest(connectionPath.path(), settingName,
		QStringLiteral("Replaced by a newer request"));
	// A new request for a connection means a password typed for it
	// before was not accepted.
	toStore_.remove(connectionPath.path());
	queue_.append(Request{message(), connection, connectionPath.path(), settingName, hints,
		ssid, flags, ++requestSerial_});
	startNext();
	return {};
}

void WifiSecretAgent::startNext() {
	if (current_ || queue_.isEmpty()) {
		return;
	}
	current_ = queue_.takeFirst();
	askedField_.clear();
	const bool requestNew = (current_->flags & RequestNew) != 0;
	if (requestNew || !QKeychain::isAvailable()) {
		askOrFail();
		return;
	}
	auto* job = new QKeychain::ReadPasswordJob{WifiStoredSecrets::service(), this};
	keyringRead_ = job;
	job->setKey(WifiStoredSecrets::key(uuidOf(current_->connection), current_->settingName));
	const quint64 serial = current_->serial;
	connect(job, &QKeychain::Job::finished, this, [this, job, serial] {
		if (!current_ || current_->serial != serial || !askedField_.isEmpty()) {
			return; // cancelled, or the user is already being asked
		}
		keyringTimeout_->stop();
		if (job->error() != QKeychain::NoError) {
			qInfo() << "Network: no stored secrets for" << current_->ssid << "in the keyring:"
					<< job->errorString();
		} else if (const auto secrets = WifiStoredSecrets::complete(
					   current_->connection, current_->settingName, job->textData(), false)) {
			qInfo() << "Network: using the secrets stored in the keyring for" << current_->ssid;
			const QDBusMessage reply =
				current_->message.createReply(QVariant::fromValue(*secrets));
			if (!QDBusConnection::systemBus().send(reply)) {
				qWarning() << "Network: could not send the secrets to NetworkManager";
			}
			finishCurrent();
			return;
		} else {
			qInfo() << "Network: the keyring entry for" << current_->ssid
					<< "does not hold every needed secret";
		}
		askOrFail();
	});
	keyringTimeout_->start();
	job->start();
}

void WifiSecretAgent::askOrFail() {
	if (!current_) {
		return;
	}
	keyringTimeout_->stop();
	const bool mayAsk = (current_->flags & (AllowInteraction | RequestNew)) != 0;
	const QString field = mayAsk
		? WifiStoredSecrets::askableField(current_->connection, current_->settingName,
			  current_->hints, (current_->flags & RequestNew) != 0)
		: QString{};
	if (field.isEmpty()) {
		endCurrent(NoSecrets, mayAsk
				? QStringLiteral("The missing secret cannot be asked for in the panel")
				: QStringLiteral("No stored secrets and no interaction allowed"));
		return;
	}
	askedField_ = field;
	qInfo() << "Network: asking for" << field << "of" << current_->ssid
			<< ((current_->flags & RequestNew) ? "(previous one rejected)" : "");
	emit passwordRequested(current_->ssid);
}

bool WifiSecretAgent::providePassword(const QString& ssid, const QString& password) {
	if (!current_ || askedField_.isEmpty() || current_->ssid != ssid || password.isEmpty()) {
		return false;
	}
	const NMVariantMapMap secrets{
		{current_->settingName, QVariantMap{{askedField_, password}}}};
	const QDBusMessage reply = current_->message.createReply(QVariant::fromValue(secrets));
	if (!QDBusConnection::systemBus().send(reply)) {
		qWarning() << "Network: could not send the password to NetworkManager";
	}
	const uint secretFlags = current_->connection.value(current_->settingName)
								 .value(WifiStoredSecrets::flagsField(askedField_))
								 .toUInt();
	toStore_.insert(current_->connectionPath,
		Entered{uuidOf(current_->connection), current_->settingName, askedField_, password,
			secretFlags});
	finishCurrent();
	return true;
}

bool WifiSecretAgent::cancelPassword(const QString& ssid) {
	if (!current_ || askedField_.isEmpty() || current_->ssid != ssid) {
		return false;
	}
	endCurrent(UserCanceled, QStringLiteral("User canceled the password request"));
	return true;
}

void WifiSecretAgent::finishCurrent() {
	keyringTimeout_->stop();
	// A request dropped while its keyring read still runs (e.g. a locked
	// KWallet waiting for its unlock prompt) must not keep holding back
	// later keyring jobs.
	if (askedField_.isEmpty()) {
		abandonKeyringJob(keyringRead_);
	}
	keyringRead_.clear();
	const bool wasAsking = !askedField_.isEmpty();
	current_.reset();
	askedField_.clear();
	if (wasAsking) {
		emit passwordRequestEnded();
	}
	startNext();
}

void WifiSecretAgent::endCurrent(Error error, const QString& explanation) {
	if (!current_) {
		return;
	}
	sendError(error, explanation, current_->message);
	finishCurrent();
}

void WifiSecretAgent::CancelGetSecrets(
	const QDBusObjectPath& connectionPath, const QString& settingName) {
	// CancelGetSecrets itself is answered by QtDBus; the cancelled
	// GetSecrets must still get its error reply.
	dropRequest(connectionPath.path(), settingName,
		QStringLiteral("NetworkManager cancelled the request"));
}

void WifiSecretAgent::dropRequest(
	const QString& connectionPath, const QString& settingName, const QString& explanation) {
	for (qsizetype i = queue_.size() - 1; i >= 0; --i) {
		if (queue_.at(i).connectionPath == connectionPath &&
			queue_.at(i).settingName == settingName) {
			sendError(AgentCanceled, explanation, queue_.at(i).message);
			queue_.removeAt(i);
		}
	}
	if (current_ && current_->connectionPath == connectionPath &&
		current_->settingName == settingName) {
		qInfo() << "Network: the secrets request for" << current_->ssid << "ended:" << explanation;
		endCurrent(AgentCanceled, explanation);
	}
}

void WifiSecretAgent::reset() {
	for (const Request& each : std::as_const(queue_)) {
		sendError(AgentCanceled, QStringLiteral("NetworkManager went away"), each.message);
	}
	queue_.clear();
	toStore_.clear();
	if (current_) {
		endCurrent(AgentCanceled, QStringLiteral("NetworkManager went away"));
	}
}

void WifiSecretAgent::SaveSecrets(
	const NMVariantMapMap& connection, const QDBusObjectPath& connectionPath) {
	// NetworkManager sends the agent-owned secrets of a connection after it
	// was added or updated (nm-settings-connection.c update_auth_cb), e.g.
	// by the settings application. They are written where Plasma keeps
	// them (plasma-nm kded/secretagent.cpp processSaveSecrets): one keyring
	// entry per setting. Unlike Plasma, a call without secrets deletes
	// nothing: NetworkManager also sends one after an update that carried
	// no secrets, and the stored ones must survive it.
	Q_UNUSED(connectionPath)
	if (!QKeychain::isAvailable()) {
		return;
	}
	const QString uuid = uuidOf(connection);
	if (uuid.isEmpty()) {
		return;
	}
	const NetworkManager::ConnectionSettings settings{connection};
	for (const NetworkManager::Setting::Ptr& setting : settings.settings()) {
		const NMStringMap secrets = setting->secretsToStringMap();
		if (secrets.isEmpty()) {
			continue;
		}
		QJsonObject json;
		for (auto it = secrets.cbegin(); it != secrets.cend(); ++it) {
			json.insert(it.key(), it.value());
		}
		auto* write = new QKeychain::WritePasswordJob{WifiStoredSecrets::service(), this};
		write->setKey(WifiStoredSecrets::key(uuid, setting->name()));
		write->setTextData(QString::fromUtf8(QJsonDocument{json}.toJson(QJsonDocument::Compact)));
		const QString name = settings.id();
		limitKeyringJob(write, [name] {
			qWarning() << "Network: the keyring did not answer; the secrets of" << name
					   << "are not stored";
		});
		connect(write, &QKeychain::Job::finished, this, [write, name] {
			if (write->error() != QKeychain::NoError) {
				qWarning() << "Network: storing the secrets of" << name
						   << "in the keyring failed:" << write->errorString();
			} else {
				qInfo() << "Network: stored the secrets of" << name << "in the keyring";
			}
		});
		write->start();
	}
}

void WifiSecretAgent::DeleteSecrets(
	const NMVariantMapMap& connection, const QDBusObjectPath& connectionPath) {
	toStore_.remove(connectionPath.path());
	// The connection was deleted: its keyring entries go too, as Plasma
	// does (kded/secretagent.cpp processDeleteSecrets).
	const QString uuid = uuidOf(connection);
	if (!QKeychain::isAvailable() || uuid.isEmpty()) {
		return;
	}
	for (auto it = connection.cbegin(); it != connection.cend(); ++it) {
		auto* remove = new QKeychain::DeletePasswordJob{WifiStoredSecrets::service(), this};
		remove->setKey(WifiStoredSecrets::key(uuid, it.key()));
		limitKeyringJob(remove, [] { qWarning() << "Network: the keyring did not answer"; });
		remove->start();
	}
}

void WifiSecretAgent::connectionFailed(const QString& connectionPath) {
	toStore_.remove(connectionPath);
}

void WifiSecretAgent::connectionActivated(const QString& connectionPath) {
	const auto it = toStore_.constFind(connectionPath);
	if (it == toStore_.constEnd()) {
		return;
	}
	const Entered entered = it.value();
	toStore_.erase(it);
	storeEntered(connectionPath, entered);
}

void WifiSecretAgent::storeEntered(const QString& connectionPath, const Entered& entered) {
	// The connection says where its secret is kept, as plasma-nm follows
	// it (kded/secretagent.cpp saves only agent-owned secrets):
	// "not saved" means ask every time, a system-owned secret belongs in
	// NetworkManager, an agent-owned one in the keyring.
	if (entered.flags & NetworkManager::Setting::NotSaved) {
		return;
	}
	if (!(entered.flags & NetworkManager::Setting::AgentOwned)) {
		storeInConnection(connectionPath, entered);
		return;
	}
	if (!QKeychain::isAvailable() || entered.uuid.isEmpty()) {
		storeInConnection(connectionPath, entered);
		return;
	}
	// Plasma keeps all secrets of a setting in one keyring entry
	// (kded/secretagent.cpp processSaveSecrets); keep the others.
	const QString key = WifiStoredSecrets::key(entered.uuid, entered.settingName);
	auto* read = new QKeychain::ReadPasswordJob{WifiStoredSecrets::service(), this};
	read->setKey(key);
	limitKeyringJob(read, [this, connectionPath, entered] {
		qWarning() << "Network: the keyring did not answer";
		storeInConnection(connectionPath, entered);
	});
	connect(read, &QKeychain::Job::finished, this, [this, read, key, connectionPath, entered] {
		// Only an entry that was read, or one that does not exist yet, may
		// be replaced: writing after a failed read would drop the other
		// secrets Plasma keeps in the same entry.
		if (read->error() != QKeychain::NoError && read->error() != QKeychain::EntryNotFound) {
			qWarning() << "Network: reading the keyring failed:" << read->errorString();
			storeInConnection(connectionPath, entered);
			return;
		}
		QJsonObject secrets = QJsonDocument::fromJson(read->textData().toUtf8()).object();
		secrets.insert(entered.field, entered.password);
		auto* write = new QKeychain::WritePasswordJob{WifiStoredSecrets::service(), this};
		write->setKey(key);
		write->setTextData(QString::fromUtf8(QJsonDocument{secrets}.toJson(QJsonDocument::Compact)));
		limitKeyringJob(write, [this, connectionPath, entered] {
			qWarning() << "Network: the keyring did not answer";
			storeInConnection(connectionPath, entered);
		});
		connect(write, &QKeychain::Job::finished, this, [this, write, connectionPath, entered] {
			if (write->error() != QKeychain::NoError) {
				qWarning() << "Network: storing the password in the keyring failed:"
						   << write->errorString();
				storeInConnection(connectionPath, entered);
				return;
			}
			qInfo() << "Network: stored the password in the keyring";
		});
		write->start();
	});
	read->start();
}

void WifiSecretAgent::limitKeyringJob(QKeychain::Job* job, std::function<void()> onTimeout) {
	// The timer belongs to the job, so it goes away with a job that
	// finished (QtKeychain jobs delete themselves after finished()).
	auto* timer = new QTimer{job};
	timer->setSingleShot(true);
	connect(job, &QKeychain::Job::finished, timer, &QTimer::stop);
	connect(timer, &QTimer::timeout, this, [this, job, onTimeout = std::move(onTimeout)] {
		// A finished() that still arrives before the deletion must not
		// store the password a second time.
		disconnect(job, &QKeychain::Job::finished, this, nullptr);
		onTimeout();
		abandonKeyringJob(job);
	});
	timer->start(keyringTimeoutMs);
}

void WifiSecretAgent::storeInConnection(const QString& connectionPath, const Entered& entered) {
	// An agent-owned secret written into NetworkManager would silently
	// become a system-wide one; when the keyring fails it is not kept and
	// is asked for again next time.
	if (entered.flags & NetworkManager::Setting::AgentOwned) {
		qWarning() << "Network: the keyring is not usable; the password is not stored";
		return;
	}
	const NetworkManager::Connection::Ptr connection =
		NetworkManager::findConnection(connectionPath);
	if (!connection) {
		return;
	}
	// GetSettings carries no secrets, and an Update that holds one secret
	// replaces all stored secrets of the connection. The stored ones are
	// read first and sent along, so only the typed one changes.
	auto* secretsWatcher =
		new QDBusPendingCallWatcher{connection->secrets(entered.settingName), this};
	connect(secretsWatcher, &QDBusPendingCallWatcher::finished, this,
		[this, connection, entered](QDBusPendingCallWatcher* read) {
			read->deleteLater();
			const QDBusPendingReply<NMVariantMapMap> stored = *read;
			if (stored.isError()) {
				qWarning() << "Network: reading the stored secrets of" << connection->name()
						   << "failed, the password is not stored:" << stored.error().message();
				return;
			}
			NMVariantMapMap settings = connection->settings()->toMap();
			const NMVariantMapMap secrets = stored.value();
			for (auto it = secrets.cbegin(); it != secrets.cend(); ++it) {
				QVariantMap setting = settings.value(it.key());
				for (auto field = it.value().cbegin(); field != it.value().cend(); ++field) {
					setting.insert(field.key(), field.value());
				}
				settings.insert(it.key(), setting);
			}
			QVariantMap setting = settings.value(entered.settingName);
			setting.insert(entered.field, entered.password);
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
						qInfo() << "Network: stored the password of" << name << "in NetworkManager";
					}
					finished->deleteLater();
				});
		});
}

} // namespace pane::daemon

// Compiled here rather than in mocs_compilation.cpp: NetworkManagerQt
// declares metatypes (generictypes.h) that other moc output in that file
// instantiates first.
#include "pane/daemon/moc_WifiSecretAgent.cpp"

// Compiled here rather than in AUTOMOC's mocs_compilation.cpp: there a
// moc of another header has already instantiated QList<QVariantMap>'s
// metatype, and NetworkManagerQt's Q_DECLARE_METATYPE(NMVariantMapList)
// would then redefine it.
#include "moc_WifiSecretAgent.cpp"
