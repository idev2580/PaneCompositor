// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/ConnectionForm.hpp"

#include <QDBusArgument>
#include <QHostAddress>
#include <QStringList>
#include <QUuid>

#include <arpa/inet.h>

#include <cctype>

namespace pane::daemon::ConnectionForm {
namespace {

// Setting and property names: NetworkManager "settings" D-Bus format
// (libnm-core-impl nm-setting-*.c "---dbus---" blocks).
const QString connectionKey = QStringLiteral("connection");
const QString wirelessKey = QStringLiteral("802-11-wireless");
const QString wiredKey = QStringLiteral("802-3-ethernet");
const QString securityKey = QStringLiteral("802-11-wireless-security");
const QString eapKey = QStringLiteral("802-1x");
const QString ipv4Key = QStringLiteral("ipv4");
const QString ipv6Key = QStringLiteral("ipv6");

QString str(const QVariantMap& map, const QString& key) {
	return map.value(key).toString();
}

QStringList stringList(const QVariant& value) {
	if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
		return qdbus_cast<QStringList>(value);
	}
	return value.toStringList();
}

QList<uint> uintList(const QVariant& value) {
	if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
		return qdbus_cast<QList<uint>>(value);
	}
	return value.value<QList<uint>>();
}

QList<QByteArray> byteArrayList(const QVariant& value) {
	if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
		QList<QByteArray> result;
		const QDBusArgument argument = value.value<QDBusArgument>();
		argument.beginArray();
		while (!argument.atEnd()) {
			QByteArray each;
			argument >> each;
			result.append(each);
		}
		argument.endArray();
		return result;
	}
	return value.value<QList<QByteArray>>();
}

QList<QVariantMap> mapList(const QVariant& value) {
	if (value.metaType() == QMetaType::fromType<QDBusArgument>()) {
		return qdbus_cast<QList<QVariantMap>>(value);
	}
	return value.value<QList<QVariantMap>>();
}

QString connectionType(const NMVariantMapMap& settings) {
	const QString type = str(settings.value(connectionKey), QStringLiteral("type"));
	if (type == wirelessKey) {
		return QStringLiteral("wifi");
	}
	if (type == wiredKey) {
		return QStringLiteral("ethernet");
	}
	if (type == QStringLiteral("vpn") || type == QStringLiteral("wireguard")) {
		return QStringLiteral("vpn");
	}
	return QStringLiteral("other");
}

QString securityOf(const NMVariantMapMap& settings) {
	if (!settings.contains(securityKey)) {
		return QStringLiteral("none");
	}
	const QString keyMgmt = str(settings.value(securityKey), QStringLiteral("key-mgmt"));
	if (keyMgmt == QStringLiteral("none")) {
		return QStringLiteral("wep");
	}
	if (keyMgmt == QStringLiteral("wpa-psk") || keyMgmt == QStringLiteral("wpa-none")) {
		return QStringLiteral("psk");
	}
	if (keyMgmt == QStringLiteral("sae")) {
		return QStringLiteral("sae");
	}
	if (keyMgmt == QStringLiteral("owe")) {
		return QStringLiteral("owe");
	}
	if (keyMgmt == QStringLiteral("wpa-eap")) {
		return QStringLiteral("eap");
	}
	// ieee8021x (dynamic WEP), wpa-eap-suite-b-192 and anything newer.
	return QStringLiteral("other");
}

// The secret field of a security type and the setting holding it.
std::optional<std::pair<QString, QString>> secretField(const QString& security) {
	if (security == QStringLiteral("psk") || security == QStringLiteral("sae")) {
		return std::pair{securityKey, QStringLiteral("psk")};
	}
	if (security == QStringLiteral("wep")) {
		return std::pair{securityKey, QStringLiteral("wep-key0")};
	}
	if (security == QStringLiteral("eap")) {
		return std::pair{eapKey, QStringLiteral("password")};
	}
	return std::nullopt;
}

QString flagsKey(const QString& field) {
	return field.startsWith(QStringLiteral("wep-key")) ? QStringLiteral("wep-key-flags")
													   : field + QStringLiteral("-flags");
}

QString storageName(uint flags) {
	if (flags & 0x1) {
		return QStringLiteral("user");
	}
	if (flags & 0x2) {
		return QStringLiteral("ask");
	}
	return QStringLiteral("system");
}

std::optional<uint> storageFlags(const QString& name) {
	if (name == QStringLiteral("system")) {
		return 0u;
	}
	if (name == QStringLiteral("user")) {
		return 1u;
	}
	if (name == QStringLiteral("ask")) {
		return 2u;
	}
	return std::nullopt;
}

QString macChoice(const QVariantMap& device) {
	const QString assigned = str(device, QStringLiteral("assigned-mac-address"));
	if (assigned.isEmpty()) {
		return device.value(QStringLiteral("cloned-mac-address")).toByteArray().isEmpty()
			? QStringLiteral("default")
			: QStringLiteral("other");
	}
	static const QStringList known{QStringLiteral("permanent"), QStringLiteral("preserve"),
		QStringLiteral("random"), QStringLiteral("stable")};
	return known.contains(assigned) ? assigned : QStringLiteral("other");
}

QStringList addressesOf(const QVariantMap& ip, bool v6) {
	QStringList result;
	if (ip.contains(QStringLiteral("address-data"))) {
		for (const QVariantMap& each : mapList(ip.value(QStringLiteral("address-data")))) {
			result.append(each.value(QStringLiteral("address")).toString() + QLatin1Char('/') +
				QString::number(each.value(QStringLiteral("prefix")).toUInt()));
		}
		return result;
	}
	// Only the deprecated form (an old NetworkManager).
	if (!v6) {
		const QDBusArgument argument =
			ip.value(QStringLiteral("addresses")).value<QDBusArgument>();
		if (argument.currentType() == QDBusArgument::ArrayType) {
			for (const QList<uint>& each : qdbus_cast<QList<QList<uint>>>(argument)) {
				if (each.size() >= 2) {
					result.append(QHostAddress{ntohl(each.at(0))}.toString() +
						QLatin1Char('/') + QString::number(each.at(1)));
				}
			}
		}
	}
	return result;
}

QStringList dnsOf(const QVariantMap& ip, bool v6) {
	if (ip.contains(QStringLiteral("dns-data"))) {
		return stringList(ip.value(QStringLiteral("dns-data")));
	}
	QStringList result;
	if (v6) {
		for (const QByteArray& each : byteArrayList(ip.value(QStringLiteral("dns")))) {
			if (each.size() == 16) {
				result.append(QHostAddress{reinterpret_cast<const quint8*>(each.constData())}
						.toString());
			}
		}
	} else {
		for (uint each : uintList(ip.value(QStringLiteral("dns")))) {
			// Network byte order (nm-setting-ip4-config.c "dns").
			result.append(QHostAddress{ntohl(each)}.toString());
		}
	}
	return result;
}

void addIpForm(QVariantMap& form, const QVariantMap& ip, bool v6) {
	const QString prefix = v6 ? QStringLiteral("ipv6") : QStringLiteral("ipv4");
	form.insert(prefix + QStringLiteral("Method"),
		ip.value(QStringLiteral("method"), QStringLiteral("auto")).toString());
	form.insert(prefix + QStringLiteral("Addresses"), addressesOf(ip, v6));
	form.insert(prefix + QStringLiteral("Gateway"), str(ip, QStringLiteral("gateway")));
	form.insert(prefix + QStringLiteral("Dns"), dnsOf(ip, v6));
	form.insert(prefix + QStringLiteral("IgnoreAutoDns"),
		ip.value(QStringLiteral("ignore-auto-dns")).toBool());
}

QString caCertPath(const QVariantMap& eap) {
	QByteArray value = eap.value(QStringLiteral("ca-cert")).toByteArray();
	static const QByteArray scheme{"file://"};
	if (!value.startsWith(scheme)) {
		return {}; // none, or a certificate kept inline (blob) or on a token
	}
	value.remove(0, scheme.size());
	if (value.endsWith('\0')) {
		value.chop(1);
	}
	return QString::fromUtf8(value);
}

bool parseAddress(const QString& text, bool v6, QVariantMap* result) {
	const QStringList parts = text.trimmed().split(QLatin1Char('/'));
	if (parts.isEmpty() || parts.size() > 2) {
		return false;
	}
	const QHostAddress address{parts.first()};
	const auto wanted = v6 ? QAbstractSocket::IPv6Protocol : QAbstractSocket::IPv4Protocol;
	if (address.isNull() || address.protocol() != wanted) {
		return false;
	}
	const uint maximum = v6 ? 128 : 32;
	uint prefix = maximum;
	if (parts.size() == 2) {
		bool ok = false;
		prefix = parts.at(1).toUInt(&ok);
		if (!ok || prefix < 1 || prefix > maximum) {
			return false;
		}
	}
	*result = QVariantMap{{QStringLiteral("address"), address.toString()},
		{QStringLiteral("prefix"), prefix}};
	return true;
}

bool isAddress(const QString& text, bool v6) {
	const QHostAddress address{text.trimmed()};
	return !address.isNull() &&
		address.protocol() == (v6 ? QAbstractSocket::IPv6Protocol : QAbstractSocket::IPv4Protocol);
}

bool applyIp(QVariantMap& ip, const QVariantMap& form, bool v6, bool dnsData, QString* error) {
	const QString prefix = v6 ? QStringLiteral("ipv6") : QStringLiteral("ipv4");
	const QString protocol = v6 ? QStringLiteral("IPv6") : QStringLiteral("IPv4");
	const auto key = [&prefix](const char* name) { return prefix + QLatin1String(name); };
	if (form.contains(key("Method"))) {
		static const QStringList v4Methods{QStringLiteral("auto"), QStringLiteral("manual"),
			QStringLiteral("link-local"), QStringLiteral("shared"), QStringLiteral("disabled")};
		static const QStringList v6Methods{QStringLiteral("auto"), QStringLiteral("dhcp"),
			QStringLiteral("manual"), QStringLiteral("link-local"), QStringLiteral("ignore"),
			QStringLiteral("disabled"), QStringLiteral("shared")};
		const QString method = form.value(key("Method")).toString();
		if (!(v6 ? v6Methods : v4Methods).contains(method)) {
			*error = QStringLiteral("Unknown %1 method: %2").arg(protocol, method);
			return false;
		}
		ip.insert(QStringLiteral("method"), method);
	}
	if (form.contains(key("Addresses")) || form.contains(key("Gateway"))) {
		QList<QVariantMap> addresses;
		const QStringList texts = form.contains(key("Addresses"))
			? form.value(key("Addresses")).toStringList()
			: addressesOf(ip, v6);
		for (const QString& text : texts) {
			if (text.trimmed().isEmpty()) {
				continue;
			}
			QVariantMap address;
			if (!parseAddress(text, v6, &address)) {
				*error = QStringLiteral("Not a valid %1 address: %2").arg(protocol, text);
				return false;
			}
			addresses.append(address);
		}
		const QString gateway = form.contains(key("Gateway"))
			? form.value(key("Gateway")).toString().trimmed()
			: str(ip, QStringLiteral("gateway"));
		if (!gateway.isEmpty() && !isAddress(gateway, v6)) {
			*error = QStringLiteral("Not a valid %1 gateway: %2").arg(protocol, gateway);
			return false;
		}
		// address-data and gateway replace the deprecated "addresses",
		// which NetworkManager would otherwise prefer (nm-setting-ip4-config.c).
		ip.remove(QStringLiteral("addresses"));
		ip.remove(QStringLiteral("address-labels"));
		ip.insert(QStringLiteral("address-data"), QVariant::fromValue(addresses));
		if (gateway.isEmpty()) {
			ip.remove(QStringLiteral("gateway"));
		} else {
			ip.insert(QStringLiteral("gateway"), gateway);
		}
	}
	if (ip.value(QStringLiteral("method")).toString() == QStringLiteral("manual") &&
		mapList(ip.value(QStringLiteral("address-data"))).isEmpty() &&
		addressesOf(ip, v6).isEmpty()) {
		*error = QStringLiteral("Manual %1 needs at least one address").arg(protocol);
		return false;
	}
	if (form.contains(key("Dns"))) {
		QStringList servers;
		for (const QString& each : form.value(key("Dns")).toStringList()) {
			const QString server = each.trimmed();
			if (server.isEmpty()) {
				continue;
			}
			// dns-data entries may name a DNS-over-TLS server after "#"
			// (nm-setting-ip-config.c dns-data).
			const QString address = server.section(QLatin1Char('#'), 0, 0);
			if (!isAddress(address, v6)) {
				*error = QStringLiteral("Not a valid %1 DNS server: %2").arg(protocol, server);
				return false;
			}
			const QString name = server.section(QLatin1Char('#'), 1);
			servers.append(QHostAddress{address}.toString() +
				(name.isEmpty() ? QString{} : QLatin1Char('#') + name));
		}
		if (dnsData || ip.contains(QStringLiteral("dns-data"))) {
			// dns-data (NetworkManager 1.48) replaces the deprecated "dns".
			ip.remove(QStringLiteral("dns"));
			ip.insert(QStringLiteral("dns-data"), servers);
		} else if (v6) {
			// Older NetworkManager: "dns" aay of 16-byte addresses.
			QList<QByteArray> raw;
			for (const QString& each : servers) {
				const Q_IPV6ADDR address = QHostAddress{each.section(QLatin1Char('#'), 0, 0)}.toIPv6Address();
				raw.append(QByteArray{reinterpret_cast<const char*>(address.c), 16});
			}
			ip.insert(QStringLiteral("dns"), QVariant::fromValue(raw));
		} else {
			// Older NetworkManager: "dns" au in network byte order.
			QList<uint> raw;
			for (const QString& each : servers) {
				raw.append(htonl(QHostAddress{each.section(QLatin1Char('#'), 0, 0)}.toIPv4Address()));
			}
			ip.insert(QStringLiteral("dns"), QVariant::fromValue(raw));
		}
	}
	if (form.contains(key("IgnoreAutoDns"))) {
		ip.insert(QStringLiteral("ignore-auto-dns"), form.value(key("IgnoreAutoDns")).toBool());
	}
	return true;
}

// WEP key format NetworkManager expects (nm-setting-wireless-security.c
// wep-key-type): 1 a key (5 or 13 characters, 10 or 26 hex digits),
// 2 a passphrase it hashes.
uint wepKeyType(const QString& key) {
	const QByteArray bytes = key.toUtf8();
	bool hex = (bytes.size() == 10 || bytes.size() == 26);
	for (char each : bytes) {
		hex = hex && std::isxdigit(static_cast<unsigned char>(each));
	}
	return bytes.size() == 5 || bytes.size() == 13 || hex ? 1 : 2;
}

bool applySecurity(NMVariantMapMap& settings, const QVariantMap& form,
	std::optional<Secret>* secret, QString* error) {
	static const QStringList securityKeys{QStringLiteral("security"),
		QStringLiteral("passwordStorage"), QStringLiteral("password"),
		QStringLiteral("eapMethod"), QStringLiteral("phase2"), QStringLiteral("identity"),
		QStringLiteral("anonymousIdentity"), QStringLiteral("caCert"), QStringLiteral("domain")};
	bool touched = false;
	for (const QString& each : securityKeys) {
		touched = touched || form.contains(each);
	}
	if (!touched) {
		return true;
	}
	const QString current = securityOf(settings);
	const QString security = form.value(QStringLiteral("security"), current).toString();
	QVariantMap wireless = settings.value(wirelessKey);
	if (security == QStringLiteral("other")) {
		if (current != QStringLiteral("other")) {
			*error = QStringLiteral("This security type cannot be chosen");
			return false;
		}
		return true; // kept as it is
	}
	if (security == QStringLiteral("none")) {
		settings.remove(securityKey);
		settings.remove(eapKey);
		wireless.remove(QStringLiteral("security"));
		settings.insert(wirelessKey, wireless);
		return true;
	}
	static const QStringList known{QStringLiteral("wep"), QStringLiteral("psk"),
		QStringLiteral("sae"), QStringLiteral("owe"), QStringLiteral("eap")};
	if (!known.contains(security)) {
		*error = QStringLiteral("Unknown security type: %1").arg(security);
		return false;
	}
	QVariantMap sec = settings.value(securityKey);
	const QString keyMgmt = security == QStringLiteral("wep") ? QStringLiteral("none")
		: security == QStringLiteral("psk")                   ? QStringLiteral("wpa-psk")
		: security == QStringLiteral("eap")                   ? QStringLiteral("wpa-eap")
															  : security;
	if (security != current) {
		// Fields of the type left behind would contradict the new one.
		for (const char* each : {"psk", "psk-flags", "wep-key0", "wep-key1", "wep-key2",
				 "wep-key3", "wep-key-flags", "wep-key-type", "wep-tx-keyidx", "leap-username",
				 "leap-password", "leap-password-flags", "auth-alg"}) {
			sec.remove(QLatin1String(each));
		}
	}
	sec.insert(QStringLiteral("key-mgmt"), keyMgmt);
	if (security == QStringLiteral("wep") && !sec.contains(QStringLiteral("auth-alg"))) {
		sec.insert(QStringLiteral("auth-alg"), QStringLiteral("open"));
	}
	settings.insert(securityKey, sec);
	wireless.insert(QStringLiteral("security"), securityKey);
	settings.insert(wirelessKey, wireless);

	if (security == QStringLiteral("eap")) {
		QVariantMap eap = settings.value(eapKey);
		const QString method = form.value(QStringLiteral("eapMethod"),
			stringList(eap.value(QStringLiteral("eap"))).value(0, QStringLiteral("peap")))
								   .toString();
		static const QStringList methods{
			QStringLiteral("peap"), QStringLiteral("ttls"), QStringLiteral("pwd")};
		if (!methods.contains(method)) {
			*error = QStringLiteral("Unknown EAP method: %1").arg(method);
			return false;
		}
		eap.insert(QStringLiteral("eap"), QStringList{method});
		if (method == QStringLiteral("pwd")) {
			eap.remove(QStringLiteral("phase2-auth"));
			eap.remove(QStringLiteral("phase2-autheap"));
		} else if (form.contains(QStringLiteral("phase2")) ||
			(str(eap, QStringLiteral("phase2-auth")).isEmpty() &&
				str(eap, QStringLiteral("phase2-autheap")).isEmpty())) {
			const QString phase2 =
				form.value(QStringLiteral("phase2"), QStringLiteral("mschapv2")).toString();
			static const QStringList phase2s{QStringLiteral("mschapv2"), QStringLiteral("mschap"),
				QStringLiteral("pap"), QStringLiteral("chap"), QStringLiteral("gtc"),
				QStringLiteral("md5")};
			if (!phase2s.contains(phase2)) {
				*error = QStringLiteral("Unknown inner authentication: %1").arg(phase2);
				return false;
			}
			// Exactly one of the two may be set.
			eap.remove(QStringLiteral("phase2-autheap"));
			eap.insert(QStringLiteral("phase2-auth"), phase2);
		}
		const auto setText = [&eap, &form](const char* formKey, const char* nmKey) {
			if (!form.contains(QLatin1String(formKey))) {
				return;
			}
			const QString value = form.value(QLatin1String(formKey)).toString().trimmed();
			if (value.isEmpty()) {
				eap.remove(QLatin1String(nmKey));
			} else {
				eap.insert(QLatin1String(nmKey), value);
			}
		};
		setText("identity", "identity");
		setText("anonymousIdentity", "anonymous-identity");
		setText("domain", "domain-suffix-match");
		if (form.contains(QStringLiteral("caCert"))) {
			const QString path = form.value(QStringLiteral("caCert")).toString().trimmed();
			if (path.isEmpty()) {
				eap.remove(QStringLiteral("ca-cert"));
			} else if (!path.startsWith(QLatin1Char('/'))) {
				*error = QStringLiteral("The CA certificate must be an absolute path");
				return false;
			} else {
				// Path scheme: "file://" + path + NUL (nm-setting-8021x.c).
				eap.insert(QStringLiteral("ca-cert"),
					QByteArray{"file://"} + path.toUtf8() + QByteArray(1, '\0'));
			}
		}
		if (str(eap, QStringLiteral("identity")).isEmpty()) {
			*error = QStringLiteral("An enterprise network needs an identity");
			return false;
		}
		settings.insert(eapKey, eap);
	} else {
		settings.remove(eapKey);
	}

	const auto field = secretField(security);
	if (!field) {
		return true; // OWE: no password
	}
	QVariantMap holder = settings.value(field->first);
	const QString flagsName = flagsKey(field->second);
	uint flags = holder.value(flagsName, 0u).toUInt();
	if (form.contains(QStringLiteral("passwordStorage"))) {
		const auto chosen = storageFlags(form.value(QStringLiteral("passwordStorage")).toString());
		if (!chosen) {
			*error = QStringLiteral("Unknown password storage");
			return false;
		}
		flags = *chosen;
	}
	holder.insert(flagsName, flags);
	const QString password = form.value(QStringLiteral("password")).toString();
	if (!password.isEmpty()) {
		// 8 to 63 bytes (nm-utils.c nm_utils_wpa_psk_valid).
		const qsizetype bytes = password.toUtf8().size();
		if (security == QStringLiteral("psk") && !(bytes >= 8 && bytes <= 63) &&
			!(password.size() == 64 &&
				QByteArray::fromHex(password.toLatin1()).toHex() == password.toLower().toLatin1())) {
			*error = QStringLiteral("A WPA password has 8 to 63 characters or 64 hex digits");
			return false;
		}
		if (security == QStringLiteral("wep")) {
			holder.insert(QStringLiteral("wep-key-type"), wepKeyType(password));
		}
		*secret = Secret{field->first, field->second, password, flags};
	}
	settings.insert(field->first, holder);
	return true;
}

// form without the keys whose value is the one toForm() gave (before).
// Lists are compared as text lists, other values as text, so a number
// sent as a double still equals the integer it was read as. A typed
// password always counts.
QVariantMap changedKeys(const QVariantMap& before, const QVariantMap& form) {
	QVariantMap result;
	for (auto it = form.cbegin(); it != form.cend(); ++it) {
		if (it.key() == QStringLiteral("password")) {
			if (!it.value().toString().isEmpty()) {
				result.insert(it.key(), it.value());
			}
			continue;
		}
		const QVariant old = before.value(it.key());
		const bool list = it.value().canConvert<QStringList>() &&
			(it.value().metaType() == QMetaType::fromType<QStringList>() ||
				it.value().metaType() == QMetaType::fromType<QVariantList>());
		const bool same = old.isValid() &&
			(list ? old.toStringList() == it.value().toStringList()
				  : old.toString() == it.value().toString());
		if (!same) {
			result.insert(it.key(), it.value());
		}
	}
	return result;
}

} // namespace

QVariantMap toForm(const NMVariantMapMap& settings) {
	const QVariantMap connection = settings.value(connectionKey);
	QVariantMap form{
		{QStringLiteral("uuid"), str(connection, QStringLiteral("uuid"))},
		{QStringLiteral("name"), str(connection, QStringLiteral("id"))},
		{QStringLiteral("type"), connectionType(settings)},
		{QStringLiteral("autoconnect"),
			connection.value(QStringLiteral("autoconnect"), true).toBool()},
		{QStringLiteral("priority"),
			connection.value(QStringLiteral("autoconnect-priority"), 0).toInt()},
		{QStringLiteral("allUsers"),
			stringList(connection.value(QStringLiteral("permissions"))).isEmpty()},
	};
	const int metered = connection.value(QStringLiteral("metered"), 0).toInt();
	form.insert(QStringLiteral("metered"),
		metered == 1 || metered == 3 ? QStringLiteral("yes")
		: metered == 2 || metered == 4 ? QStringLiteral("no")
									   : QStringLiteral("default"));
	const QString type = form.value(QStringLiteral("type")).toString();
	if (type == QStringLiteral("wifi")) {
		const QVariantMap wireless = settings.value(wirelessKey);
		form.insert(QStringLiteral("ssid"),
			QString::fromUtf8(wireless.value(QStringLiteral("ssid")).toByteArray()));
		form.insert(QStringLiteral("hidden"), wireless.value(QStringLiteral("hidden")).toBool());
		form.insert(QStringLiteral("macAddress"), macChoice(wireless));
		QString security = securityOf(settings);
		const QString eapMethod = stringList(settings.value(eapKey).value(QStringLiteral("eap"))).value(0);
		if (security == QStringLiteral("eap") && eapMethod != QStringLiteral("peap") &&
			eapMethod != QStringLiteral("ttls") && eapMethod != QStringLiteral("pwd")) {
			// TLS, LEAP, FAST and the like: kept as they are.
			security = QStringLiteral("other");
		}
		form.insert(QStringLiteral("security"), security);
		if (const auto field = secretField(security)) {
			form.insert(QStringLiteral("passwordStorage"),
				storageName(settings.value(field->first)
								.value(flagsKey(field->second), 0u)
								.toUInt()));
		}
		if (security == QStringLiteral("eap")) {
			const QVariantMap eap = settings.value(eapKey);
			form.insert(QStringLiteral("eapMethod"),
				stringList(eap.value(QStringLiteral("eap"))).value(0));
			// One of phase2-auth and phase2-autheap is set (nm-setting-8021x.c).
			const QString phase2 = str(eap, QStringLiteral("phase2-auth"));
			form.insert(QStringLiteral("phase2"),
				phase2.isEmpty() ? str(eap, QStringLiteral("phase2-autheap")) : phase2);
			form.insert(QStringLiteral("identity"), str(eap, QStringLiteral("identity")));
			form.insert(QStringLiteral("anonymousIdentity"),
				str(eap, QStringLiteral("anonymous-identity")));
			form.insert(QStringLiteral("caCert"), caCertPath(eap));
			form.insert(QStringLiteral("domain"), str(eap, QStringLiteral("domain-suffix-match")));
		}
	} else if (type == QStringLiteral("ethernet")) {
		form.insert(QStringLiteral("macAddress"), macChoice(settings.value(wiredKey)));
	}
	if (settings.contains(ipv4Key)) {
		addIpForm(form, settings.value(ipv4Key), false);
	}
	if (settings.contains(ipv6Key)) {
		addIpForm(form, settings.value(ipv6Key), true);
	}
	return form;
}

std::optional<Applied> apply(NMVariantMapMap settings, const QVariantMap& fullForm,
	const QString& login, QString* error, Target target) {
	QString ignored;
	if (!error) {
		error = &ignored;
	}
	// Only what the user changed is applied (see the header).
	const QVariantMap form = changedKeys(toForm(settings), fullForm);
	QVariantMap connection = settings.value(connectionKey);
	if (form.contains(QStringLiteral("name"))) {
		const QString name = form.value(QStringLiteral("name")).toString().trimmed();
		if (name.isEmpty()) {
			*error = QStringLiteral("The name cannot be empty");
			return std::nullopt;
		}
		connection.insert(QStringLiteral("id"), name);
	}
	if (form.contains(QStringLiteral("autoconnect"))) {
		connection.insert(
			QStringLiteral("autoconnect"), form.value(QStringLiteral("autoconnect")).toBool());
	}
	if (form.contains(QStringLiteral("priority"))) {
		connection.insert(QStringLiteral("autoconnect-priority"),
			form.value(QStringLiteral("priority")).toInt());
	}
	if (form.contains(QStringLiteral("allUsers"))) {
		if (form.value(QStringLiteral("allUsers")).toBool()) {
			connection.insert(QStringLiteral("permissions"), QStringList{});
		} else if (login.isEmpty()) {
			*error = QStringLiteral("The user name is unknown");
			return std::nullopt;
		} else {
			// "user:<name>:" (nm-setting-connection.c permissions).
			connection.insert(
				QStringLiteral("permissions"), QStringList{QStringLiteral("user:%1:").arg(login)});
		}
	}
	if (form.contains(QStringLiteral("metered"))) {
		const QString metered = form.value(QStringLiteral("metered")).toString();
		const int value = metered == QStringLiteral("yes") ? 1
			: metered == QStringLiteral("no")              ? 2
			: metered == QStringLiteral("default")         ? 0
														   : -1;
		if (value < 0) {
			*error = QStringLiteral("Unknown metered choice: %1").arg(metered);
			return std::nullopt;
		}
		connection.insert(QStringLiteral("metered"), value);
	}
	settings.insert(connectionKey, connection);

	const QString type = connectionType(settings);
	if (type == QStringLiteral("wifi")) {
		QVariantMap wireless = settings.value(wirelessKey);
		if (form.contains(QStringLiteral("ssid"))) {
			const QByteArray ssid = form.value(QStringLiteral("ssid")).toString().toUtf8();
			if (ssid.isEmpty() || ssid.size() > 32) {
				*error = QStringLiteral("The network name must have 1 to 32 bytes");
				return std::nullopt;
			}
			wireless.insert(QStringLiteral("ssid"), ssid);
		}
		if (form.contains(QStringLiteral("hidden"))) {
			wireless.insert(QStringLiteral("hidden"), form.value(QStringLiteral("hidden")).toBool());
		}
		settings.insert(wirelessKey, wireless);
	}
	if (form.contains(QStringLiteral("macAddress")) &&
		(type == QStringLiteral("wifi") || type == QStringLiteral("ethernet"))) {
		const QString key = type == QStringLiteral("wifi") ? wirelessKey : wiredKey;
		QVariantMap device = settings.value(key);
		const QString choice = form.value(QStringLiteral("macAddress")).toString();
		static const QStringList known{QStringLiteral("permanent"), QStringLiteral("preserve"),
			QStringLiteral("random"), QStringLiteral("stable")};
		if (choice == QStringLiteral("default")) {
			device.remove(QStringLiteral("assigned-mac-address"));
			device.remove(QStringLiteral("cloned-mac-address"));
		} else if (known.contains(choice)) {
			device.remove(QStringLiteral("cloned-mac-address"));
			device.insert(QStringLiteral("assigned-mac-address"), choice);
		} else if (choice != QStringLiteral("other")) {
			*error = QStringLiteral("Unknown MAC address choice: %1").arg(choice);
			return std::nullopt;
		}
		settings.insert(key, device);
	}

	Applied applied;
	const QString securityBefore = securityOf(settings);
	if (type == QStringLiteral("wifi") && !applySecurity(settings, form, &applied.secret, error)) {
		return std::nullopt;
	}
	if (type == QStringLiteral("wifi")) {
		const QString securityAfter = securityOf(settings);
		applied.securityChanged = securityAfter != securityBefore;
		if (!applied.securityChanged && !applied.secret &&
			form.contains(QStringLiteral("passwordStorage"))) {
			if (const auto field = secretField(securityAfter)) {
				applied.moveSecretsOf = field->first;
			}
		}
	}
	for (const bool v6 : {false, true}) {
		const QString key = v6 ? ipv6Key : ipv4Key;
		QVariantMap ip = settings.value(key);
		if (!applyIp(ip, form, v6, target.dnsData, error)) {
			return std::nullopt;
		}
		if (!ip.isEmpty()) {
			settings.insert(key, ip);
		}
	}
	applied.settings = settings;
	return applied;
}

NMVariantMapMap newWifi(const QString& ssid) {
	return NMVariantMapMap{
		{connectionKey,
			QVariantMap{{QStringLiteral("id"), ssid},
				{QStringLiteral("uuid"), QUuid::createUuid().toString(QUuid::WithoutBraces)},
				{QStringLiteral("type"), wirelessKey}}},
		{wirelessKey,
			QVariantMap{{QStringLiteral("ssid"), ssid.toUtf8()},
				{QStringLiteral("mode"), QStringLiteral("infrastructure")}}},
		{ipv4Key, QVariantMap{{QStringLiteral("method"), QStringLiteral("auto")}}},
		{ipv6Key, QVariantMap{{QStringLiteral("method"), QStringLiteral("auto")}}},
	};
}

} // namespace pane::daemon::ConnectionForm
