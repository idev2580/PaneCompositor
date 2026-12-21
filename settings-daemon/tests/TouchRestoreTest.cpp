// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/TouchRestore.hpp"

#include <QtTest>

using pane::daemon::filterPresentTouch;

class TouchRestoreTest : public QObject {
	Q_OBJECT

private slots:
	void keepsLiveIdsInStoredOrder();
	void dropsStaleIds();
	void namesNeverMatchIds();
	void emptyStoredStaysEmpty();
};

void TouchRestoreTest::keepsLiveIdsInStoredOrder() {
	const QStringList stored{
		QStringLiteral("touch:B|1|2|3"),
		QStringLiteral("touch:A|4|5|6"),
	};
	const QStringList live{
		QStringLiteral("touch:A|4|5|6"),
		QStringLiteral("touch:B|1|2|3"),
	};
	// Stored order wins: the first entry is the combo-box pick.
	QCOMPARE(filterPresentTouch(stored, live), stored);
}

void TouchRestoreTest::dropsStaleIds() {
	const QStringList stored{
		QStringLiteral("touch:Gone|1|2|3"),
		QStringLiteral("touch:Here|4|5|6"),
	};
	const QStringList live{QStringLiteral("touch:Here|4|5|6")};
	QCOMPARE(filterPresentTouch(stored, live),
		QStringList{QStringLiteral("touch:Here|4|5|6")});
	QVERIFY(filterPresentTouch(stored, {}).isEmpty());
}

void TouchRestoreTest::namesNeverMatchIds() {
	// Regression: the restore path once compared stored IDs against
	// live device names, so no manual assignment ever survived a
	// restart (an ID never equals a bare name).
	const QStringList stored{QStringLiteral("touch:ELAN|04f3:2b7c||")};
	const QStringList names{QStringLiteral("ELAN")};
	QVERIFY(filterPresentTouch(stored, names).isEmpty());
	QCOMPARE(filterPresentTouch(stored, stored), stored);
}

void TouchRestoreTest::emptyStoredStaysEmpty() {
	// No stored assignment means "leave the compositor mapping alone";
	// the caller skips the push instead of clearing it.
	QVERIFY(filterPresentTouch({}, {QStringLiteral("touch:A|||")}).isEmpty());
}

QTEST_MAIN(TouchRestoreTest)

#include "TouchRestoreTest.moc"
