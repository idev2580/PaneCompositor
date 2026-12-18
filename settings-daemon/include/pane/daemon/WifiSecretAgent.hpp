#pragma once

#include <NetworkManagerQt/SecretAgent>

#include <QDBusMessage>
#include <QHash>
#include <QString>

#include <optional>

namespace pane::daemon {

// NetworkManager secret agent for Wi-Fi passwords (WPA-PSK and SAE) of
// the session. NetworkManager asks agents for secrets it does not store
// itself, for example the password of a network saved by Plasma
// (psk-flags "agent-owned", kept in KWallet by Plasma's own agent, which
// does not run in Pane). See docs/design/ControlPanel.md D21.
//
// When NetworkManager allows user interaction, the request is passed on
// through passwordRequested() and answered by providePassword() or
// cancelPassword(). After the connection activates with that password,
// the password is written back into the connection with psk-flags 0
// (stored by NetworkManager), so it is not asked again.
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
		QString connectionPath;
		QString settingName;
		QString ssid;
	};
	void endPending(Error error, const QString& explanation);

	std::optional<Pending> pending_;
	// Passwords entered by the user, by connection path, to be stored
	// once that connection activates.
	QHash<QString, QString> toStore_;
};

} // namespace pane::daemon
