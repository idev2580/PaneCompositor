// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <NetworkManagerQt/GenericTypes>

#include <QString>
#include <QStringList>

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

// The one secret of settingName the panel can ask the user for, or empty
// when what is missing is something else (a certificate, several
// values). Taken from NetworkManager's hints when they name one, else
// from NetworkManager::Setting::needSecrets(). Askable secrets: "psk",
// "wep-key0".."wep-key3", "leap-password" and the 802.1X "password".
[[nodiscard]] QString askableField(const NMVariantMapMap& connection,
	const QString& settingName, const QStringList& hints, bool requestNew);

// The flags property NetworkManager keeps for a secret field
// ("psk" -> "psk-flags", "wep-key1" -> "wep-key-flags").
[[nodiscard]] QString flagsField(const QString& field);

} // namespace WifiStoredSecrets
} // namespace pane::daemon
