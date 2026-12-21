// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/ConnectionForm.hpp"

#include <QDBusMetaType>
#include <QtTest>

namespace form = pane::daemon::ConnectionForm;

namespace {

NMVariantMapMap plasmaPsk() {
	return {{QStringLiteral("connection"),
				{{QStringLiteral("id"), QStringLiteral("Home")},
					{QStringLiteral("uuid"), QStringLiteral("1111")},
					{QStringLiteral("type"), QStringLiteral("802-11-wireless")},
					{QStringLiteral("permissions"), QStringList{QStringLiteral("user:idev:")}},
					{QStringLiteral("zone"), QStringLiteral("home")}}},
		{QStringLiteral("802-11-wireless"),
			{{QStringLiteral("ssid"), QByteArray("Home")},
				{QStringLiteral("security"), QStringLiteral("802-11-wireless-security")},
				{QStringLiteral("seen-bssids"), QStringList{QStringLiteral("00:11:22:33:44:55")}}}},
		{QStringLiteral("802-11-wireless-security"),
			{{QStringLiteral("key-mgmt"), QStringLiteral("wpa-psk")},
				{QStringLiteral("psk-flags"), 1u},
				{QStringLiteral("pmf"), 2}}},
		{QStringLiteral("ipv4"),
			{{QStringLiteral("method"), QStringLiteral("auto")},
				{QStringLiteral("dns"), QVariant::fromValue(QList<uint>{0x08080808u})}}},
		{QStringLiteral("ipv6"), {{QStringLiteral("method"), QStringLiteral("auto")}}}};
}

} // namespace

class ConnectionFormTest : public QObject {
	Q_OBJECT

private slots:
	void initTestCase() {
		qDBusRegisterMetaType<QList<QVariantMap>>();
		qDBusRegisterMetaType<QList<uint>>();
	}

	void readsPlasmaProfile() {
		const QVariantMap f = form::toForm(plasmaPsk());
		QCOMPARE(f.value("type").toString(), QStringLiteral("wifi"));
		QCOMPARE(f.value("ssid").toString(), QStringLiteral("Home"));
		QCOMPARE(f.value("security").toString(), QStringLiteral("psk"));
		QCOMPARE(f.value("passwordStorage").toString(), QStringLiteral("user"));
		QCOMPARE(f.value("allUsers").toBool(), false);
		QCOMPARE(f.value("ipv4Dns").toStringList(), QStringList{QStringLiteral("8.8.8.8")});
		QVERIFY(!f.contains("password"));
	}

	void keepsUnknownProperties() {
		QString error;
		const auto applied = form::apply(plasmaPsk(), {{"autoconnect", false}}, "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(applied->settings.value("connection").value("zone").toString(),
			QStringLiteral("home"));
		QCOMPARE(applied->settings.value("802-11-wireless-security").value("pmf").toInt(), 2);
		QCOMPARE(applied->settings.value("connection").value("autoconnect").toBool(), false);
		QVERIFY(!applied->secret);
	}

	void passwordGoesToSecret() {
		QString error;
		const auto applied =
			form::apply(plasmaPsk(), {{"password", "correct horse"}}, "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QVERIFY(applied->secret);
		QCOMPARE(applied->secret->field, QStringLiteral("psk"));
		QCOMPARE(applied->secret->flags, 1u);
		// The password itself is not written into the profile by apply().
		QVERIFY(!applied->settings.value("802-11-wireless-security").contains("psk"));
	}

	void shortWpaPasswordRejected() {
		QString error;
		QVERIFY(!form::apply(plasmaPsk(), {{"password", "short"}}, "idev", &error));
		QVERIFY(!error.isEmpty());
	}

	void manualIpv4() {
		QString error;
		const auto applied = form::apply(plasmaPsk(),
			{{"ipv4Method", "manual"}, {"ipv4Addresses", QStringList{"192.168.0.10/24"}},
				{"ipv4Gateway", "192.168.0.1"}, {"ipv4Dns", QStringList{"1.1.1.1", ""}}},
			"idev", &error);
		QVERIFY2(applied, qPrintable(error));
		const QVariantMap ip = applied->settings.value("ipv4");
		QCOMPARE(ip.value("method").toString(), QStringLiteral("manual"));
		const auto addresses = ip.value("address-data").value<QList<QVariantMap>>();
		QCOMPARE(addresses.size(), 1);
		QCOMPARE(addresses.first().value("address").toString(), QStringLiteral("192.168.0.10"));
		QCOMPARE(addresses.first().value("prefix").toUInt(), 24u);
		QCOMPARE(ip.value("gateway").toString(), QStringLiteral("192.168.0.1"));
		// The deprecated "dns" would win over dns-data, so it is gone.
		QVERIFY(!ip.contains("dns"));
		QCOMPARE(ip.value("dns-data").toStringList(), QStringList{QStringLiteral("1.1.1.1")});
	}

	void manualWithoutAddressRejected() {
		QString error;
		QVERIFY(!form::apply(plasmaPsk(), {{"ipv4Method", "manual"}}, "idev", &error));
		QVERIFY(!form::apply(plasmaPsk(),
			{{"ipv4Method", "manual"}, {"ipv4Addresses", QStringList{"300.1.1.1/24"}}}, "idev",
			&error));
	}

	void allUsersClearsPermissions() {
		QString error;
		const auto applied = form::apply(plasmaPsk(), {{"allUsers", true}}, "idev", &error);
		QVERIFY(applied);
		QVERIFY(applied->settings.value("connection").value("permissions").toStringList().isEmpty());
		const auto mine = form::apply(plasmaPsk(), {{"allUsers", false}}, "idev", &error);
		QCOMPARE(mine->settings.value("connection").value("permissions").toStringList(),
			QStringList{QStringLiteral("user:idev:")});
	}

	void switchToEnterprise() {
		QString error;
		const auto applied = form::apply(plasmaPsk(),
			{{"security", "eap"}, {"eapMethod", "peap"}, {"phase2", "mschapv2"},
				{"identity", "student"}, {"caCert", "/etc/ssl/ca.pem"}, {"password", "pw"}},
			"idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(applied->settings.value("802-11-wireless-security").value("key-mgmt").toString(),
			QStringLiteral("wpa-eap"));
		QVERIFY(!applied->settings.value("802-11-wireless-security").contains("psk-flags"));
		const QVariantMap eap = applied->settings.value("802-1x");
		QCOMPARE(eap.value("eap").toStringList(), QStringList{QStringLiteral("peap")});
		QCOMPARE(eap.value("ca-cert").toByteArray(), QByteArray("file:///etc/ssl/ca.pem\0", 23));
		QCOMPARE(applied->secret->setting, QStringLiteral("802-1x"));
		QCOMPARE(form::toForm(applied->settings).value("caCert").toString(),
			QStringLiteral("/etc/ssl/ca.pem"));
	}

	void switchToOpen() {
		QString error;
		const auto applied = form::apply(plasmaPsk(), {{"security", "none"}}, "idev", &error);
		QVERIFY(applied);
		QVERIFY(!applied->settings.contains("802-11-wireless-security"));
		QVERIFY(!applied->settings.value("802-11-wireless").contains("security"));
	}

	void newWifiProfile() {
		QString error;
		const auto applied = form::apply(form::newWifi("Cafe"),
			{{"security", "psk"}, {"password", "12345678"}, {"passwordStorage", "system"}}, "idev",
			&error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(form::toForm(applied->settings).value("ssid").toString(), QStringLiteral("Cafe"));
		QVERIFY(!form::toForm(applied->settings).value("uuid").toString().isEmpty());
		QCOMPARE(applied->secret->flags, 0u);
	}

	void unchangedFormChangesNothing() {
		// The settings application sends the whole form back; values it
		// did not change must leave the profile as it was.
		NMVariantMapMap profile = plasmaPsk();
		QVariantMap wireless = profile.value("802-11-wireless");
		wireless.insert("ssid", QByteArray("\xb0\xa1\xb3\xaa")); // EUC-KR, not UTF-8
		profile.insert("802-11-wireless", wireless);
		QVariantMap connection = profile.value("connection");
		connection.insert("metered", 4); // guess-no
		connection.insert("permissions", QStringList{QStringLiteral("user:someone:")});
		profile.insert("connection", connection);
		QString error;
		const auto applied = form::apply(profile, form::toForm(profile), "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(applied->settings.value("802-11-wireless").value("ssid").toByteArray(),
			QByteArray("\xb0\xa1\xb3\xaa"));
		QCOMPARE(applied->settings.value("connection").value("metered").toInt(), 4);
		QCOMPARE(applied->settings.value("connection").value("permissions").toStringList(),
			QStringList{QStringLiteral("user:someone:")});
		// The legacy dns stays as it was (no rewrite to dns-data).
		QVERIFY(applied->settings.value("ipv4").contains("dns"));
		QVERIFY(!applied->settings.value("ipv4").contains("dns-data"));
		QVERIFY(!applied->securityChanged);
		QVERIFY(applied->moveSecretsOf.isEmpty());
	}

	void legacyDnsForOldNetworkManager() {
		QString error;
		form::Target old;
		old.dnsData = false;
		const auto applied = form::apply(plasmaPsk(),
			{{"ipv4Dns", QStringList{QStringLiteral("1.1.1.1")}}}, "idev", &error, old);
		QVERIFY2(applied, qPrintable(error));
		const QVariantMap ip = applied->settings.value("ipv4");
		QVERIFY(!ip.contains("dns-data"));
		QCOMPARE(ip.value("dns").value<QList<uint>>(), QList<uint>{0x01010101u});
	}

	void phase2AutheapProfile() {
		NMVariantMapMap profile = plasmaPsk();
		QVariantMap sec = profile.value("802-11-wireless-security");
		sec.insert("key-mgmt", QStringLiteral("wpa-eap"));
		sec.remove("psk-flags");
		profile.insert("802-11-wireless-security", sec);
		profile.insert("802-1x",
			{{QStringLiteral("eap"), QStringList{QStringLiteral("ttls")}},
				{QStringLiteral("phase2-autheap"), QStringLiteral("gtc")},
				{QStringLiteral("identity"), QStringLiteral("me")}});
		const QVariantMap shown = form::toForm(profile);
		QCOMPARE(shown.value("security").toString(), QStringLiteral("eap"));
		QCOMPARE(shown.value("phase2").toString(), QStringLiteral("gtc"));
		QString error;
		// An unrelated edit keeps phase2-autheap.
		QVariantMap edited = shown;
		edited.insert("autoconnect", false);
		auto applied = form::apply(profile, edited, "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(applied->settings.value("802-1x").value("phase2-autheap").toString(),
			QStringLiteral("gtc"));
		QVERIFY(!applied->settings.value("802-1x").contains("phase2-auth"));
		// Choosing an inner method replaces it: only one may be set.
		edited.insert("phase2", "mschapv2");
		applied = form::apply(profile, edited, "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QVERIFY(!applied->settings.value("802-1x").contains("phase2-autheap"));
		QCOMPARE(applied->settings.value("802-1x").value("phase2-auth").toString(),
			QStringLiteral("mschapv2"));
	}

	void unknownEapMethodIsKept() {
		NMVariantMapMap profile = plasmaPsk();
		QVariantMap sec = profile.value("802-11-wireless-security");
		sec.insert("key-mgmt", QStringLiteral("wpa-eap"));
		profile.insert("802-11-wireless-security", sec);
		profile.insert("802-1x", {{QStringLiteral("eap"), QStringList{QStringLiteral("tls")}},
									 {QStringLiteral("identity"), QStringLiteral("me")}});
		const QVariantMap shown = form::toForm(profile);
		QCOMPARE(shown.value("security").toString(), QStringLiteral("other"));
		QVariantMap edited = shown;
		edited.insert("name", "Office");
		QString error;
		const auto applied = form::apply(profile, edited, "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(applied->settings.value("802-1x").value("eap").toStringList(),
			QStringList{QStringLiteral("tls")});
	}

	void storageChangeMovesSecrets() {
		QString error;
		const auto applied =
			form::apply(plasmaPsk(), {{"passwordStorage", "system"}}, "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(applied->moveSecretsOf, QStringLiteral("802-11-wireless-security"));
		const auto switched = form::apply(plasmaPsk(),
			{{"security", "wep"}, {"password", "abcde"}}, "idev", &error);
		QVERIFY2(switched, qPrintable(error));
		QVERIFY(switched->securityChanged);
	}

	void dnsOverTlsNameKept() {
		QString error;
		const auto applied = form::apply(plasmaPsk(),
			{{"ipv4Dns", QStringList{QStringLiteral("1.1.1.1#cloudflare-dns.com")}}}, "idev", &error);
		QVERIFY2(applied, qPrintable(error));
		QCOMPARE(applied->settings.value("ipv4").value("dns-data").toStringList(),
			QStringList{QStringLiteral("1.1.1.1#cloudflare-dns.com")});
	}

	void koreanWpaPasswordCountsBytes() {
		QString error;
		// 21 characters but 63 bytes in UTF-8: accepted. 22 (66 bytes): not.
		QVERIFY2(form::apply(plasmaPsk(), {{"password", QString(21, QChar(0xD55C))}}, "idev", &error),
			qPrintable(error));
		QVERIFY(!form::apply(plasmaPsk(), {{"password", QString(22, QChar(0xD55C))}}, "idev", &error));
	}
};

QTEST_GUILESS_MAIN(ConnectionFormTest)
#include "ConnectionFormTest.moc"
