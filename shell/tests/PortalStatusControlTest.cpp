// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/PortalStatusControl.hpp"

#include <QSignalSpy>
#include <QtTest/QtTest>

class PortalStatusControlTest : public QObject {
	Q_OBJECT

private Q_SLOTS:
	void tracksActiveScreenCastAndRemoteDesktopFlags() {
		pane::shell::PortalStatusControl control;
		QSignalSpy spy{&control, &pane::shell::PortalStatusControl::changed};

		QVariantMap castOnly;
		castOnly.insert(QStringLiteral("id"), QStringLiteral("/s/1"));
		castOnly.insert(QStringLiteral("app_id"), QStringLiteral("com.obsproject.Studio"));
		castOnly.insert(QStringLiteral("screencast"), true);
		castOnly.insert(QStringLiteral("remote_desktop"), false);

		control.setSessionsForTest({castOnly});
		QCOMPARE(control.activeCount(), 1);
		QVERIFY(control.hasScreenCast());
		QVERIFY(!control.hasRemoteDesktop());
		QVERIFY(spy.count() >= 1);

		QVariantMap remoteSession;
		remoteSession.insert(QStringLiteral("id"), QStringLiteral("/s/2"));
		remoteSession.insert(QStringLiteral("app_id"), QStringLiteral("com.example.Agent"));
		remoteSession.insert(QStringLiteral("screencast"), true);
		remoteSession.insert(QStringLiteral("remote_desktop"), true);

		control.setSessionsForTest({castOnly, remoteSession});
		QCOMPARE(control.activeCount(), 2);
		QVERIFY(control.hasScreenCast());
		QVERIFY(control.hasRemoteDesktop());

		control.setSessionsForTest({});
		QCOMPARE(control.activeCount(), 0);
		QVERIFY(!control.hasScreenCast());
		QVERIFY(!control.hasRemoteDesktop());
	}
};

QTEST_MAIN(PortalStatusControlTest)
#include "PortalStatusControlTest.moc"
