#pragma once

#include <NetworkManagerQt/GenericTypes>

#include <QString>

#include <optional>

namespace pane::daemon {

// Wi-Fi secrets that Plasma (plasma-nm) keeps in the user's keyring
// through QtKeychain. See docs/design/ControlPanel.md D28.
namespace WifiStoredSecrets {

// QtKeychain service name plasma-nm stores network secrets under
// (plasma-nm kded/secretagent.cpp, keychainService).
[[nodiscard]] QString service();

// Key of one setting's secrets: "{<connection uuid>};<setting name>",
// e.g. "{1234-...};802-11-wireless-security" (plasma-nm storageKey()).
[[nodiscard]] QString key(const QString& connectionUuid, const QString& settingName);

// Fills the secrets of settingName in connection from storedJson (the
// JSON object plasma-nm wrote, e.g. {"psk":"..."}). Returns the secrets
// to hand to NetworkManager, or nothing when the stored ones are missing
// or not enough (NetworkManager::Setting::needSecrets()).
[[nodiscard]] std::optional<NMVariantMapMap> complete(const NMVariantMapMap& connection,
	const QString& settingName, const QString& storedJson, bool requestNew);

// Name of the secret field the user types for settingName:
// "password" for 802-1x, "psk" otherwise.
[[nodiscard]] QString passwordField(const QString& settingName);

} // namespace WifiStoredSecrets
} // namespace pane::daemon
