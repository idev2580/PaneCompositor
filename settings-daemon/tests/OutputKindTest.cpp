// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/OutputKind.hpp"

#include <QtTest>

using pane::daemon::OutputKind;

class OutputKindTest : public QObject {
	Q_OBJECT

private slots:
	void internalConnectors();
	void externalConnectors();
};

void OutputKindTest::internalConnectors() {
	QVERIFY(OutputKind::isInternalConnector(QStringLiteral("eDP-1")));
	QVERIFY(OutputKind::isInternalConnector(QStringLiteral("LVDS-1")));
	QVERIFY(OutputKind::isInternalConnector(QStringLiteral("DSI-2")));
}

void OutputKindTest::externalConnectors() {
	QVERIFY(!OutputKind::isInternalConnector(QStringLiteral("HDMI-A-1")));
	QVERIFY(!OutputKind::isInternalConnector(QStringLiteral("DP-3")));
	QVERIFY(!OutputKind::isInternalConnector(QStringLiteral("WL-1")));
	QVERIFY(!OutputKind::isInternalConnector(QStringLiteral("HEADLESS-1")));
	QVERIFY(!OutputKind::isInternalConnector(QStringLiteral("eDP")));
	QVERIFY(!OutputKind::isInternalConnector(QStringLiteral("")));
}

QTEST_MAIN(OutputKindTest)

#include "OutputKindTest.moc"
