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

	void passwordField() {
		QCOMPARE(secrets::passwordField(QStringLiteral("802-1x")), QStringLiteral("password"));
		QCOMPARE(secrets::passwordField(QStringLiteral("802-11-wireless-security")),
			QStringLiteral("psk"));
	}
};

QTEST_GUILESS_MAIN(WifiStoredSecretsTest)
#include "WifiStoredSecretsTest.moc"
