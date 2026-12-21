// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <NetworkManagerQt/GenericTypes>

#include <QDBusMessage>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

class QTimer;

namespace pane::daemon {

// The saved NetworkManager connection profiles, for the settings
// application: listing, editing, adding, deleting, (de)activating, and
// the live details of active connections. NetworkService exposes this
// on org.pane.Settings.Network (docs/controls/QuickControlsDbus.md,
// docs/design/ControlPanel.md D51).
//
// Profiles are edited as NetworkManager sends them (Settings.Connection
// GetSettings), so properties Pane does not know survive an edit
// (ConnectionForm.hpp).
class NetworkConnections final : public QObject {
	Q_OBJECT

public:
	explicit NetworkConnections(QObject* parent = nullptr);

	// One map per profile: uuid (s), name (s), type (s: "wifi",
	// "ethernet", "vpn", "other"), ssid (s, Wi-Fi), state (s:
	// "connected", "connecting" or ""), autoconnect (b), priority (i),
	// allUsers (b). Active ones first, then by name.
	[[nodiscard]] QList<QVariantMap> list() const;
	// The form of the profile (ConnectionForm::toForm), or an empty map.
	[[nodiscard]] QVariantMap form(const QString& uuid) const;
	// Live details of the profile while it is active, else an empty map:
	// interface (s), hwAddress (s), ipv4Addresses/ipv6Addresses (as,
	// "address/prefix"), ipv4Gateway/ipv6Gateway (s), ipv4Dns/ipv6Dns
	// (as); for Wi-Fi also ssid (s), bssid (s), frequency (u, MHz),
	// bitrate (i, kbit/s), strength (i, %), security (s).
	[[nodiscard]] QVariantMap details(const QString& uuid) const;
	// Starts saving form into the profile. Returns "" when started (the
	// result comes as updateFinished), else why it was not.
	QString update(const QString& uuid, const QVariantMap& form);
	// Starts adding a Wi-Fi profile from form (ssid required) and
	// connecting it. Returns {uuid, error}; a non-empty uuid means started
	// and the result comes as updateFinished(uuid, ...).
	QVariantMap addWifi(const QVariantMap& form, const QString& deviceUni,
		const QString& accessPointPath);
	bool remove(const QString& uuid);
	bool activate(const QString& uuid);
	bool deactivate(const QString& uuid);
	// Answers request (a delayed D-Bus reply) with the saved password of
	// the profile, or "" when it has none or it cannot be read.
	void replySecret(const QString& uuid, const QDBusMessage& request);

signals:
	void changed();
	// error is empty on success.
	void updateFinished(const QString& uuid, const QString& error);

private:
	void watchAll();
	void watchConnection(const QString& path);
	void watchActive(const QString& path);
	void scheduleChanged();
	void sendUpdate(const QString& uuid, const QString& path, const NMVariantMapMap& settings);

	QTimer* changedTimer_;
};

} // namespace pane::daemon
