// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/PinHash.hpp"

#include <QTemporaryDir>
#include <QTest>

class PinHashTest : public QObject {
	Q_OBJECT
private Q_SLOTS:
	void validPins() {
		QVERIFY(pane::lockscreen::isValidPin(QStringLiteral("1234")));
		QVERIFY(pane::lockscreen::isValidPin(QStringLiteral("00000000")));
		QVERIFY(!pane::lockscreen::isValidPin(QStringLiteral("123")));
		QVERIFY(!pane::lockscreen::isValidPin(QStringLiteral("12a4")));
		QVERIFY(!pane::lockscreen::isValidPin(QStringLiteral("１２３４")));
		QVERIFY(!pane::lockscreen::isValidPin(QString(33, QLatin1Char('1'))));
	}
	void hashAndVerify() {
		const QByteArray hash = pane::lockscreen::hashPin("2468");
		QVERIFY(hash.startsWith("$y$"));
		QVERIFY(pane::lockscreen::verifyPin("2468", hash));
		QVERIFY(!pane::lockscreen::verifyPin("2469", hash));
		QVERIFY(!pane::lockscreen::verifyPin("2468", QByteArray{}));
		QVERIFY(pane::lockscreen::hashPin("2468") != hash);
	}
	void storeAndRemove() {
		QTemporaryDir home;
		QVERIFY(home.isValid());
		qputenv("XDG_CONFIG_HOME", home.path().toLocal8Bit());
		QVERIFY(!pane::lockscreen::pinIsSet());
		const QByteArray hash = pane::lockscreen::hashPin("1357");
		QVERIFY(pane::lockscreen::writePinHash(hash));
		QCOMPARE(pane::lockscreen::readPinHash(), hash);
		QFile file{pane::lockscreen::pinFilePath()};
		QCOMPARE(file.permissions() &
				(QFileDevice::ReadGroup | QFileDevice::ReadOther),
			QFileDevice::Permissions{});
		QVERIFY(pane::lockscreen::removePinHash());
		QVERIFY(!pane::lockscreen::pinIsSet());
	}
	void refusesUnsafeFiles() {
		QTemporaryDir home;
		QVERIFY(home.isValid());
		qputenv("XDG_CONFIG_HOME", home.path().toLocal8Bit());
		const QByteArray hash = pane::lockscreen::hashPin("1357");
		QVERIFY(pane::lockscreen::writePinHash(hash));
		QFile file{pane::lockscreen::pinFilePath()};
		// Readable by others: ignored.
		QVERIFY(file.setPermissions(QFileDevice::ReadOwner |
			QFileDevice::WriteOwner | QFileDevice::ReadOther));
		QVERIFY(!pane::lockscreen::pinIsSet());
		// A weak hash method (MD5 crypt): ignored.
		QVERIFY(pane::lockscreen::writePinHash(
			"$1$saltsalt$0dGbPvxBUmPKtTa8M7Fnh."));
		QVERIFY(!pane::lockscreen::pinIsSet());
	}
};

QTEST_GUILESS_MAIN(PinHashTest)
#include "PinHashTest.moc"
