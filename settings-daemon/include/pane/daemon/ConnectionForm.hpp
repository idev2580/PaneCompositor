#pragma once

#include <NetworkManagerQt/GenericTypes>

#include <QString>
#include <QVariantMap>

#include <optional>

namespace pane::daemon::ConnectionForm {

// Converts between a NetworkManager connection profile, as its D-Bus
// GetSettings returns it (a{sa{sv}}, NetworkManager's "settings" D-Bus
// format), and the flat map the settings application edits
// (docs/controls/QuickControlsDbus.md "연결 편집 양식").
//
// Edits are made on the profile as NetworkManager sent it, so every
// property Pane does not know is sent back unchanged. Of a deprecated
// D-Bus property and its replacement, only the replacement is written
// and the deprecated one removed: NetworkManager prefers the deprecated
// one when both are present (libnm-core-impl nm-setting.c
// _nm_setting_use_legacy_property).

// A password typed in the form, and where it is to be kept.
struct Secret {
	QString setting; // "802-11-wireless-security" or "802-1x"
	QString field;   // "psk", "wep-key0" or "password"
	QString value;
	// NetworkManager::Setting::SecretFlagType: 0 NetworkManager keeps it,
	// 1 the user's keyring (agent-owned), 2 asked every time.
	uint flags = 0;
};

struct Applied {
	NMVariantMapMap settings;
	std::optional<Secret> secret;
};

// The form of a profile. Keys are listed in QuickControlsDbus.md; the
// password is never included.
QVariantMap toForm(const NMVariantMapMap& settings);

// The profile with form applied. Keys missing from form keep their
// value. Returns std::nullopt and sets error for an invalid form (a bad
// address, a manual method without an address, an unknown choice).
// login is the user name written into the permissions when the profile
// is not for all users.
std::optional<Applied> apply(NMVariantMapMap settings, const QVariantMap& form,
	const QString& login, QString* error);

// A new Wi-Fi profile with a fresh UUID for ssid, to be completed with
// apply().
NMVariantMapMap newWifi(const QString& ssid);

} // namespace pane::daemon::ConnectionForm
