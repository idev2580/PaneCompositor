// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/MonitorId.hpp"

#include <QtTest>

using pane::daemon::MonitorId;

class MonitorIdTest : public QObject {
	Q_OBJECT

private slots:
	void fullInfo();
	void missingSerial();
	void noEdidFallsBackToDescription();
	void noInfoAtAll();
	void sameModelDifferentPorts();
	void isMonitorId();
};

void MonitorIdTest::fullInfo() {
	const QVariantMap info{
		{QStringLiteral("make"), QStringLiteral("ACME")},
		{QStringLiteral("model"), QStringLiteral("X24")},
		{QStringLiteral("serial"), QStringLiteral("12345")},
		{QStringLiteral("description"), QStringLiteral("ACME X24 12345")},
	};
	QCOMPARE(MonitorId::fromInfo(QStringLiteral("DP-1"), info),
		QStringLiteral("mon:DP-1|ACME X24|12345"));
}

void MonitorIdTest::missingSerial() {
	const QVariantMap info{
		{QStringLiteral("make"), QStringLiteral("ACME")},
		{QStringLiteral("model"), QStringLiteral("X24")},
	};
	QCOMPARE(MonitorId::fromInfo(QStringLiteral("DP-1"), info),
		QStringLiteral("mon:DP-1|ACME X24|"));
}

void MonitorIdTest::noEdidFallsBackToDescription() {
	const QVariantMap info{
		{QStringLiteral("description"), QStringLiteral("Foo Panel")},
	};
	QCOMPARE(MonitorId::fromInfo(QStringLiteral("DSI-1"), info),
		QStringLiteral("mon:DSI-1|Foo Panel|"));
}

void MonitorIdTest::noInfoAtAll() {
	QCOMPARE(MonitorId::fromInfo(QStringLiteral("DP-1"), {}),
		QStringLiteral("mon:DP-1||"));
}

void MonitorIdTest::sameModelDifferentPorts() {
	const QVariantMap info{
		{QStringLiteral("make"), QStringLiteral("ACME")},
		{QStringLiteral("model"), QStringLiteral("X24")},
	};
	const QString left = MonitorId::fromInfo(QStringLiteral("DP-1"), info);
	const QString right = MonitorId::fromInfo(QStringLiteral("HDMI-A-1"), info);
	QVERIFY(left != right);
}

void MonitorIdTest::isMonitorId() {
	QVERIFY(MonitorId::isMonitorId(QStringLiteral("mon:DP-1||")));
	QVERIFY(!MonitorId::isMonitorId(QStringLiteral("DP-1")));
	QVERIFY(!MonitorId::isMonitorId(QString{}));
}

QTEST_MAIN(MonitorIdTest)

#include "MonitorIdTest.moc"
