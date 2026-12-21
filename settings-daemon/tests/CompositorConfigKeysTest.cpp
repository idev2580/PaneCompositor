// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/CompositorConfigKeys.hpp"

#include <QtTest>

using pane::daemon::CompositorConfigKeys;

class CompositorConfigKeysTest : public QObject {
	Q_OBJECT

private slots:
	void keepsCompositorKeys();
	void dropsDaemonKeys();
};

void CompositorConfigKeysTest::keepsCompositorKeys() {
	const QVariantMap config{{QStringLiteral("width"), 1920},
		{QStringLiteral("height"), 1080}, {QStringLiteral("refresh"), 60000},
		{QStringLiteral("scale"), 1.5}, {QStringLiteral("transform"), 1u},
		{QStringLiteral("x"), 0}, {QStringLiteral("y"), 0},
		{QStringLiteral("enabled"), true}};
	QStringList dropped;
	QCOMPARE(CompositorConfigKeys::filter(config, &dropped), config);
	QVERIFY(dropped.isEmpty());
}

void CompositorConfigKeysTest::dropsDaemonKeys() {
	const QVariantMap config{{QStringLiteral("transform"), 1u},
		{QStringLiteral("auto_rotate"), true},
		{QStringLiteral("rotation_offset"), 90},
		{QStringLiteral("touch"), QStringList{QStringLiteral("t")}}};
	QStringList dropped;
	const QVariantMap result = CompositorConfigKeys::filter(config, &dropped);
	QCOMPARE(result,
		(QVariantMap{{QStringLiteral("transform"), 1u}}));
	dropped.sort();
	QCOMPARE(dropped,
		(QStringList{QStringLiteral("auto_rotate"),
			QStringLiteral("rotation_offset"), QStringLiteral("touch")}));
}

QTEST_MAIN(CompositorConfigKeysTest)
#include "CompositorConfigKeysTest.moc"
