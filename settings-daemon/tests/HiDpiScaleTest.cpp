// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/HiDpiScale.hpp"

#include <QtTest>

using pane::daemon::HiDpiScale;

class HiDpiScaleTest : public QObject {
	Q_OBJECT

private slots:
	void unknownPhysicalSize();
	void standardDisplaysStayAt1x();
	void hiDpiDisplaysRecommendScale();
};

void HiDpiScaleTest::unknownPhysicalSize() {
	QCOMPARE(HiDpiScale::dpi(1920, 1080, 0, 0), 0.0);
	QCOMPARE(HiDpiScale::dpi(1920, 1080, 16, 9), 0.0);
	QCOMPARE(HiDpiScale::recommendedScale(1920, 1080, 0, 0), 1.0);
	QCOMPARE(HiDpiScale::recommendedScale(3840, 2160, 16, 9), 1.0);
}

void HiDpiScaleTest::standardDisplaysStayAt1x() {
	// 24" 1920x1080 (~92 DPI)
	QCOMPARE(HiDpiScale::recommendedScale(1920, 1080, 531, 299), 1.0);
	// 27" 2560x1440 (~109 DPI)
	QCOMPARE(HiDpiScale::recommendedScale(2560, 1440, 597, 336), 1.0);
}

void HiDpiScaleTest::hiDpiDisplaysRecommendScale() {
	// 27" 4K 3840x2160 (~163 DPI -> 1.5x)
	QCOMPARE(HiDpiScale::recommendedScale(3840, 2160, 597, 336), 1.5);
	// 13.3" 2560x1600 (~227 DPI -> 2.0x)
	QCOMPARE(HiDpiScale::recommendedScale(2560, 1600, 286, 179), 2.0);
	// 15.6" 4K 3840x2160 (~282 DPI -> 2.5x)
	QCOMPARE(HiDpiScale::recommendedScale(3840, 2160, 345, 194), 2.5);
}

QTEST_MAIN(HiDpiScaleTest)

#include "HiDpiScaleTest.moc"
