#pragma once

#include <NetworkManagerQt/SecretAgent>

#include <QDBusMessage>
#include <QHash>
#include <QString>

#include <optional>

namespace pane::daemon {

// NetworkManager secret agent for Wi-Fi passwords (WPA-PSK/SAE "psk" and
// 802.1X "password") of the session. NetworkManager asks agents for
// secrets it does not store itself, for example the password of a
// network saved by Plasma (flags "agent-owned", kept in the keyring by
// Plasma's own agent, which does not run in Pane).
//
// The agent first reads the password Plasma stored in the keyring
// (QtKeychain, WifiStoredSecrets; docs/design/ControlPanel.md D28). Only
// when there is none and NetworkManager allows user interaction, the
// request is passed on through passwordRequested() and answered by
// providePassword() or cancelPassword(). After the connection activates
// with an entered password, it is written back into the connection with
// flags 0 (stored by NetworkManager), so it is not asked again (D21).
class WifiSecretAgent final : public NetworkManager::SecretAgent {
	Q_OBJECT

public:
	explicit WifiSecretAgent(QObject* parent = nullptr);

	// SSID of the network waiting for a password, or empty.
	[[nodiscard]] QString pendingSsid() const;
	bool providePassword(const QString& ssid, const QString& password);
	bool cancelPassword(const QString& ssid);
	// Called when connectionPath became active; stores a password
	// entered for it.
	void connectionActivated(const QString& connectionPath);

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
	struct Pending {
		QDBusMessage message;
		NMVariantMapMap connection;
		QString connectionPath;
		QString settingName;
		QString ssid;
		uint flags = 0;
		quint64 serial = 0;
	};
	struct Entered {
		QString settingName;
		QString password;
	};
	// Asks the user through passwordRequested() when NetworkManager
	// allows it, otherwise answers NoSecrets.
	void askOrFail();
	void endPending(Error error, const QString& explanation);

	std::optional<Pending> pending_;
	// True once pending_ was passed on to the user (not while the
	// keyring is still being read).
	bool asking_ = false;
	quint64 requestSerial_ = 0;
	// Passwords entered by the user, by connection path, to be stored
	// once that connection activates.
	QHash<QString, Entered> toStore_;
};

} // namespace pane::daemon
