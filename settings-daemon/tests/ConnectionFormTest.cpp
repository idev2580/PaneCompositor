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
	void initTestCase() { qDBusRegisterMetaType<QList<QVariantMap>>(); }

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
};

QTEST_GUILESS_MAIN(ConnectionFormTest)
#include "ConnectionFormTest.moc"
