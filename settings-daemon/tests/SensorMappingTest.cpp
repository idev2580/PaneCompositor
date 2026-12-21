// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/SensorMonitor.hpp"

#include <QtTest>

using pane::daemon::SensorMonitor;

class SensorMappingTest : public QObject {
	Q_OBJECT

private slots:
	void knownOrientations();
	void unknownOrientations();
};

void SensorMappingTest::knownOrientations() {
	QCOMPARE(SensorMonitor::orientationToTransform(QStringLiteral("normal")),
		std::optional<unsigned>{0});
	QCOMPARE(SensorMonitor::orientationToTransform(QStringLiteral("right-up")),
		std::optional<unsigned>{3});
	QCOMPARE(SensorMonitor::orientationToTransform(QStringLiteral("bottom-up")),
		std::optional<unsigned>{2});
	QCOMPARE(SensorMonitor::orientationToTransform(QStringLiteral("left-up")),
		std::optional<unsigned>{1});
}

void SensorMappingTest::unknownOrientations() {
	QVERIFY(!SensorMonitor::orientationToTransform(QStringLiteral("")).has_value());
	QVERIFY(!SensorMonitor::orientationToTransform(QStringLiteral("upside-down")).has_value());
	QVERIFY(!SensorMonitor::orientationToTransform(QStringLiteral("NORMAL")).has_value());
}

QTEST_MAIN(SensorMappingTest)

#include "SensorMappingTest.moc"
