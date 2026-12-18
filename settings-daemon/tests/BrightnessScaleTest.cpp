#include "pane/daemon/BrightnessScale.hpp"

#include <QtTest>

using pane::daemon::BrightnessScale;

class BrightnessScaleTest : public QObject {
	Q_OBJECT

private slots:
	void toRaw();
	void toFraction();
	void roundTrip();
};

void BrightnessScaleTest::toRaw() {
	QCOMPARE(BrightnessScale::toRaw(0.0, 255), 0U);
	QCOMPARE(BrightnessScale::toRaw(1.0, 255), 255U);
	QCOMPARE(BrightnessScale::toRaw(0.5, 100), 50U);
	QCOMPARE(BrightnessScale::toRaw(-0.2, 100), 0U);
	QCOMPARE(BrightnessScale::toRaw(1.7, 100), 100U);
	QCOMPARE(BrightnessScale::toRaw(0.5, 0), 0U);
}

void BrightnessScaleTest::toFraction() {
	QCOMPARE(BrightnessScale::toFraction(0, 255), 0.0);
	QCOMPARE(BrightnessScale::toFraction(255, 255), 1.0);
	QCOMPARE(BrightnessScale::toFraction(50, 100), 0.5);
	QCOMPARE(BrightnessScale::toFraction(300, 100), 1.0);
	QCOMPARE(BrightnessScale::toFraction(10, 0), 0.0);
}

void BrightnessScaleTest::roundTrip() {
	for (unsigned raw = 0; raw <= 96000; raw += 1200) {
		QCOMPARE(BrightnessScale::toRaw(
					 BrightnessScale::toFraction(raw, 96000), 96000),
			raw);
	}
}

QTEST_MAIN(BrightnessScaleTest)

#include "BrightnessScaleTest.moc"
