#include "pane/settings/ShellSettingsClient.hpp"

#include <QtTest>

using pane::settings::ShellSettingsClient;

// Without a settings daemon on the session bus the client must stay
// unusable-but-harmless: unavailable, default values, failed applies.
class ShellSettingsClientTest : public QObject {
	Q_OBJECT

private slots:
	void missingDaemon();
};

void ShellSettingsClientTest::missingDaemon() {
	ShellSettingsClient client;
	QVERIFY(!client.available());
	QCOMPARE(client.barPosition(), QStringLiteral("top"));
	QCOMPARE(client.barMonitors(), QStringLiteral("primary"));
	QVERIFY(!client.setBarPosition(QStringLiteral("bottom")));
	QVERIFY(!client.setBarMonitors(QStringLiteral("all")));
	client.refresh();
	QVERIFY(!client.available());
	// Failed applies keep the last known values for display.
	QCOMPARE(client.barPosition(), QStringLiteral("top"));
	QCOMPARE(client.barMonitors(), QStringLiteral("primary"));
}

QTEST_MAIN(ShellSettingsClientTest)

#include "ShellSettingsClientTest.moc"
