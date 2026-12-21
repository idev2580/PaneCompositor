// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/RestoreTokenStore.hpp"

#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class RestoreTokenStoreTest : public QObject {
	Q_OBJECT

private Q_SLOTS:
	void persistsMode2AndEnforcesAppId() {
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("tokens.json"));

		pane::portal::RestoreTokenStore store{path};
		pane::portal::RestoreTokenEntry entry;
		entry.appId = QStringLiteral("com.example.Agent");
		entry.persistMode = 2U;
		entry.devices = 3U;
		entry.hasScreenCast = true;
		entry.sourceKind = QStringLiteral("monitor");
		entry.sourceTarget = QStringLiteral("eDP-1");
		const QString token = store.issueToken(entry);
		QVERIFY(!token.isEmpty());

		const QFileInfo info{path};
		QVERIFY(info.exists());
		QCOMPARE(info.permissions() &
				(QFileDevice::ReadGroup | QFileDevice::WriteGroup |
					QFileDevice::ReadOther | QFileDevice::WriteOther),
			QFileDevice::Permissions{});

		// Reload in a fresh store instance.
		pane::portal::RestoreTokenStore reloaded{path};
		QVERIFY(reloaded.load());
		const auto found =
			reloaded.lookup(token, QStringLiteral("com.example.Agent"));
		QVERIFY(found.has_value());
		QCOMPARE(found->devices, 3U);
		QCOMPARE(found->sourceTarget, QStringLiteral("eDP-1"));

		// Different app_id must be rejected.
		QVERIFY(!reloaded.lookup(token, QStringLiteral("com.other.App"))
					 .has_value());

		// Revoke removes from disk too.
		QVERIFY(reloaded.revoke(token));
		pane::portal::RestoreTokenStore afterRevoke{path};
		QVERIFY(afterRevoke.load());
		QVERIFY(!afterRevoke.lookup(token, QStringLiteral("com.example.Agent"))
					 .has_value());
	}

	void mode1IsInMemoryOnly() {
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("tokens.json"));

		pane::portal::RestoreTokenStore store{path};
		pane::portal::RestoreTokenEntry entry;
		entry.appId = QStringLiteral("com.example.Temp");
		entry.persistMode = 1U;
		entry.devices = 1U;
		const QString token = store.issueToken(entry);
		QVERIFY(!token.isEmpty());
		QVERIFY(store.lookup(token, entry.appId).has_value());

		pane::portal::RestoreTokenStore fresh{path};
		QVERIFY(fresh.load());
		QVERIFY(!fresh.lookup(token, entry.appId).has_value());
	}
};

QTEST_MAIN(RestoreTokenStoreTest)
#include "RestoreTokenStoreTest.moc"
