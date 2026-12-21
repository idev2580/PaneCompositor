// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/settings/DaemonObject.hpp"

#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QTest>
#include <QVariantMap>

using pane::settings::DaemonObject;

// Value conversions of DaemonObject (the D-Bus side is the daemon's API,
// tested with the daemon).
class DaemonObjectTest : public QObject {
	Q_OBJECT

private slots:
	void textArraysBecomeStringLists() {
		// A JavaScript array of strings arrives as a QVariantList; the
		// daemon reads text lists ("as"), not variant lists ("av").
		const QVariantMap form{{QStringLiteral("ipv4Dns"),
								   QVariantList{QStringLiteral("1.1.1.1"), QStringLiteral("8.8.8.8")}},
			{QStringLiteral("ipv4Addresses"), QVariantList{}},
			{QStringLiteral("priority"), 5}};
		const QVariantMap sent = DaemonObject::fromQml(form).toMap();
		QCOMPARE(sent.value(QStringLiteral("ipv4Dns")).metaType(), QMetaType::fromType<QStringList>());
		QCOMPARE(sent.value(QStringLiteral("ipv4Dns")).toStringList(),
			(QStringList{QStringLiteral("1.1.1.1"), QStringLiteral("8.8.8.8")}));
		QCOMPARE(sent.value(QStringLiteral("ipv4Addresses")).metaType(),
			QMetaType::fromType<QStringList>());
		QCOMPARE(sent.value(QStringLiteral("priority")).toInt(), 5);
	}

	void nullEntriesAreDropped() {
		const QVariantMap form{{QStringLiteral("a"), QVariant{}},
			{QStringLiteral("b"), QVariant::fromValue(nullptr)}, {QStringLiteral("c"), 1}};
		QCOMPARE(DaemonObject::fromQml(form).toMap().keys(), QStringList{QStringLiteral("c")});
	}

	void mixedArraysStayLists() {
		const QVariantList mixed{QStringLiteral("a"), 1};
		QCOMPARE(DaemonObject::fromQml(mixed).metaType(), QMetaType::fromType<QVariantList>());
	}

	void repliesUnwrapVariantsAndPaths() {
		const QVariantMap reply{
			{QStringLiteral("inner"), QVariant::fromValue(QDBusVariant{QStringLiteral("x")})},
			{QStringLiteral("path"),
				QVariant::fromValue(QDBusObjectPath{QStringLiteral("/org/x")})}};
		const QVariantMap shown = DaemonObject::toQml(reply).toMap();
		QCOMPARE(shown.value(QStringLiteral("inner")).toString(), QStringLiteral("x"));
		QCOMPARE(shown.value(QStringLiteral("path")).toString(), QStringLiteral("/org/x"));
	}
};

QTEST_GUILESS_MAIN(DaemonObjectTest)
#include "DaemonObjectTest.moc"
