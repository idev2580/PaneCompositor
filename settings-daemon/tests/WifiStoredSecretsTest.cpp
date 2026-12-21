// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/WifiStoredSecrets.hpp"

#include <NetworkManagerQt/Setting>

#include <QtTest>

namespace secrets = pane::daemon::WifiStoredSecrets;

namespace {

constexpr uint agentOwned = NetworkManager::Setting::AgentOwned;

NMVariantMapMap pskConnection() {
	return {{QStringLiteral("connection"),
				{{QStringLiteral("id"), QStringLiteral("Home")},
					{QStringLiteral("uuid"), QStringLiteral("1111")},
					{QStringLiteral("type"), QStringLiteral("802-11-wireless")}}},
		{QStringLiteral("802-11-wireless"), {{QStringLiteral("ssid"), QByteArray("Home")}}},
		{QStringLiteral("802-11-wireless-security"),
			{{QStringLiteral("key-mgmt"), QStringLiteral("wpa-psk")},
				{QStringLiteral("psk-flags"), agentOwned}}}};
}

NMVariantMapMap peapConnection() {
	return {{QStringLiteral("connection"),
				{{QStringLiteral("id"), QStringLiteral("Campus")},
					{QStringLiteral("uuid"), QStringLiteral("2222")},
					{QStringLiteral("type"), QStringLiteral("802-11-wireless")}}},
		{QStringLiteral("802-11-wireless"), {{QStringLiteral("ssid"), QByteArray("Campus")}}},
		{QStringLiteral("802-11-wireless-security"),
			{{QStringLiteral("key-mgmt"), QStringLiteral("wpa-eap")}}},
		{QStringLiteral("802-1x"),
			{{QStringLiteral("eap"), QStringList{QStringLiteral("peap")}},
				{QStringLiteral("phase2-auth"), QStringLiteral("mschapv2")},
				{QStringLiteral("identity"), QStringLiteral("user")},
				{QStringLiteral("password-flags"), agentOwned}}}};
}

} // namespace

class WifiStoredSecretsTest : public QObject {
	Q_OBJECT

private slots:
	void keyMatchesPlasma() {
		QCOMPARE(secrets::service(), QStringLiteral("Network Management"));
		QCOMPARE(secrets::key(QStringLiteral("1111"), QStringLiteral("802-11-wireless-security")),
			QStringLiteral("{1111};802-11-wireless-security"));
	}

	void pskFromStore() {
		const auto result = secrets::complete(pskConnection(),
			QStringLiteral("802-11-wireless-security"), QStringLiteral(R"({"psk":"secret123"})"),
			false);
		QVERIFY(result.has_value());
		QCOMPARE(result->value(QStringLiteral("802-11-wireless-security"))
					 .value(QStringLiteral("psk"))
					 .toString(),
			QStringLiteral("secret123"));
	}

	void eapPasswordFromStore() {
		const auto result = secrets::complete(peapConnection(), QStringLiteral("802-1x"),
			QStringLiteral(R"({"password":"pw"})"), false);
		QVERIFY(result.has_value());
		QCOMPARE(
			result->value(QStringLiteral("802-1x")).value(QStringLiteral("password")).toString(),
			QStringLiteral("pw"));
	}

	void missingOrEmptyIsNothing() {
		const QString name = QStringLiteral("802-11-wireless-security");
		QVERIFY(!secrets::complete(pskConnection(), name, QString{}, false));
		QVERIFY(!secrets::complete(pskConnection(), name, QStringLiteral("{}"), false));
		QVERIFY(!secrets::complete(pskConnection(), name, QStringLiteral("not json"), false));
		QVERIFY(!secrets::complete(
			pskConnection(), name, QStringLiteral(R"({"other":"x"})"), false));
	}

	void askableField() {
		QCOMPARE(secrets::askableField(pskConnection(),
					 QStringLiteral("802-11-wireless-security"), {}, false),
			QStringLiteral("psk"));
		QCOMPARE(secrets::askableField(peapConnection(), QStringLiteral("802-1x"), {}, false),
			QStringLiteral("password"));
		QCOMPARE(secrets::askableField(peapConnection(), QStringLiteral("802-1x"),
					 {QStringLiteral("password")}, true),
			QStringLiteral("password"));
		// A secret the panel cannot ask for (certificate key password).
		QCOMPARE(secrets::askableField(peapConnection(), QStringLiteral("802-1x"),
					 {QStringLiteral("private-key-password")}, true),
			QString{});
	}

	void flagsField() {
		QCOMPARE(secrets::flagsField(QStringLiteral("psk")), QStringLiteral("psk-flags"));
		QCOMPARE(secrets::flagsField(QStringLiteral("wep-key2")), QStringLiteral("wep-key-flags"));
		QCOMPARE(secrets::flagsField(QStringLiteral("password")),
			QStringLiteral("password-flags"));
	}
};

QTEST_GUILESS_MAIN(WifiStoredSecretsTest)
#include "WifiStoredSecretsTest.moc"
