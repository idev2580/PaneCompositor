// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/DisplaySettingsClient.hpp"

#include <QtTest>

using pane::settings::DisplaySettingsClient;

// Without a settings daemon on the session bus the client must stay
// unusable-but-harmless: unavailable, empty data, failed applies.
class DisplaySettingsClientTest : public QObject {
	Q_OBJECT

private slots:
	void missingDaemon();
	void wireConfigTypes();
};

void DisplaySettingsClientTest::missingDaemon() {
	DisplaySettingsClient client;
	QVERIFY(!client.available());
	QVERIFY(client.outputs().isEmpty());
	QVERIFY(client.selectedOutput().isEmpty());
	QVERIFY(client.outputInfo().isEmpty());
	QVERIFY(client.modes().isEmpty());
	QVERIFY(client.primary().isEmpty());
	QVERIFY(client.allInfos().isEmpty());
	QVERIFY(!client.applyConfig(QVariantMap{{QStringLiteral("scale"), 2.0}}));
	QVERIFY(!client.setPrimary(QStringLiteral("HDMI-A-1")));
	client.refresh();
	QVERIFY(!client.available());
}

void DisplaySettingsClientTest::wireConfigTypes() {
	const QVariantMap wire = DisplaySettingsClient::toWireConfig(QVariantMap{
		{QStringLiteral("width"), 1920},
		{QStringLiteral("scale"), 1.5},
		{QStringLiteral("transform"), 3},
		{QStringLiteral("enabled"), true},
	});
	QCOMPARE(wire.value(QStringLiteral("transform")).typeId(), QMetaType::UInt);
	QCOMPARE(wire.value(QStringLiteral("transform")).toUInt(), 3u);
	QCOMPARE(wire.value(QStringLiteral("scale")).typeId(), QMetaType::Double);
	QCOMPARE(wire.value(QStringLiteral("width")).toInt(), 1920);
	QCOMPARE(wire.value(QStringLiteral("enabled")).toBool(), true);
	QVERIFY(!DisplaySettingsClient::toWireConfig({}).contains(
		QStringLiteral("transform")));
}

QTEST_MAIN(DisplaySettingsClientTest)

#include "DisplaySettingsClientTest.moc"
