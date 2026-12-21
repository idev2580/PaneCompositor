// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <NetworkManagerQt/SecretAgent>

#include <QDBusMessage>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

class QTimer;

namespace QKeychain {
class Job;
}

namespace pane::daemon {

// NetworkManager secret agent of the session for Wi-Fi connections.
// NetworkManager asks agents for secrets it does not store itself, for
// example the password of a network saved by Plasma (flags "agent-owned",
// kept in KWallet by Plasma's own agent, which does not run in Pane).
//
// Requests are answered one at a time, in order (plasma-nm queues them
// the same way, kded/secretagent.cpp). For each one the agent:
// 1. reads the secrets Plasma stored in the keyring for that setting
//    (QtKeychain, WifiStoredSecrets; docs/design/ControlPanel.md D28) and
//    answers with them when NetworkManager::Setting::needSecrets() is
//    then satisfied;
// 2. otherwise, when NetworkManager allows user interaction and the
//    missing secret is a single password the panel can ask for (psk,
//    WEP key, LEAP or 802.1X password), passes the request on through
//    passwordRequested() and answers with providePassword();
// 3. otherwise answers NoSecrets.
// A password typed by the user is stored once the connection activates,
// where the secret's flags say: the keyring for agent-owned secrets (as
// Plasma does), NetworkManager for system-owned ones, nowhere for "not
// saved" (D32).
class WifiSecretAgent final : public NetworkManager::SecretAgent {
	Q_OBJECT

public:
	explicit WifiSecretAgent(QObject* parent = nullptr);

	// SSID of the network waiting for a password from the user, or empty.
	[[nodiscard]] QString pendingSsid() const;
	bool providePassword(const QString& ssid, const QString& password);
	bool cancelPassword(const QString& ssid);
	// Called when connectionPath became active; stores a password
	// entered for it.
	void connectionActivated(const QString& connectionPath);
	// Called when the activation of connectionPath failed: a password
	// entered for it was wrong and must not be stored.
	void connectionFailed(const QString& connectionPath);
	// NetworkManager went away: its requests will not be answered by
	// anyone, so drop them all.
	void reset();

signals:
	void passwordRequested(const QString& ssid);
	void passwordRequestEnded();

public slots:
	NMVariantMapMap GetSecrets(const NMVariantMapMap& connection,
		const QDBusObjectPath& connectionPath, const QString& settingName,
		const QStringList& hints, uint flags) override;
	void SaveSecrets(const NMVariantMapMap& connection,
		const QDBusObjectPath& connectionPath) override;
	void DeleteSecrets(const NMVariantMapMap& connection,
		const QDBusObjectPath& connectionPath) override;
	void CancelGetSecrets(const QDBusObjectPath& connectionPath,
		const QString& settingName) override;

private:
	struct Request {
		QDBusMessage message;
		NMVariantMapMap connection;
		QString connectionPath;
		QString settingName;
		QStringList hints;
		QString ssid;
		uint flags = 0;
		quint64 serial = 0;
	};
	struct Entered {
		QString uuid;
		QString settingName;
		QString field;
		QString password;
		// The secret's flags in the connection (NetworkManager::Setting::
		// SecretFlagType): where it is kept, or that it is never kept.
		uint flags = 0;
	};
	// Starts the next queued request when none is current.
	void startNext();
	// Asks the user when NetworkManager allows it and the panel can ask
	// for the missing secret, otherwise answers NoSecrets.
	void askOrFail();
	// Ends the current request with a D-Bus error and starts the next.
	void endCurrent(Error error, const QString& explanation);
	// Ends the current and queued requests for this setting of this
	// connection with AgentCanceled.
	void dropRequest(const QString& connectionPath, const QString& settingName,
		const QString& explanation);
	// Ends the current request after a reply was sent.
	void finishCurrent();
	// Stores entered where its flags say: nowhere (not saved), in the
	// keyring merged with what is there (agent-owned), or in
	// NetworkManager (system-owned).
	void storeEntered(const QString& connectionPath, const Entered& entered);
	void storeInConnection(const QString& connectionPath, const Entered& entered);
	// Calls onTimeout when job has not finished within the keyring
	// timeout, ignores the job's result from then on and abandons it
	// (WifiSecretAgent.cpp abandonKeyringJob).
	void limitKeyringJob(QKeychain::Job* job, std::function<void()> onTimeout);

	std::optional<Request> current_;
	QList<Request> queue_;
	// The field the user is asked for while current_ waits on the user;
	// empty while the keyring is still being read.
	QString askedField_;
	quint64 requestSerial_ = 0;
	// Gives up on a keyring read that does not answer (e.g. a locked
	// KWallet whose unlock prompt is not answered).
	QTimer* keyringTimeout_;
	// The keyring read of current_, abandoned when keyringTimeout_ fires
	// or current_ ends first.
	QPointer<QKeychain::Job> keyringRead_;
	// Passwords entered by the user, by connection path, to be stored
	// once that connection activates.
	QHash<QString, Entered> toStore_;
};

} // namespace pane::daemon
