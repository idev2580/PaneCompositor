#include "pane/daemon/SettingsStore.hpp"

#include <QTemporaryDir>
#include <QtTest>

using pane::daemon::SettingsStore;

class SettingsStoreTest : public QObject {
	Q_OBJECT

private slots:
	void roundTrip();
	void partialMerge();
	void missingFileLoadsEmpty();
	void autoRotateOutputs();
};

void SettingsStoreTest::roundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	store.setPrimary(QStringLiteral("HDMI-A-1"));
	QVariantMap config{
		{QStringLiteral("width"), 2560},
		{QStringLiteral("height"), 1440},
		{QStringLiteral("refresh"), 60000},
		{QStringLiteral("scale"), 1.5},
		{QStringLiteral("transform"), 1u},
		{QStringLiteral("x"), 1920},
		{QStringLiteral("y"), 0},
		{QStringLiteral("enabled"), true},
		{QStringLiteral("auto_rotate"), false},
	};
	store.updateOutputConfig(QStringLiteral("HDMI-A-1"), config);
	QVERIFY(store.save());

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.primary(), QStringLiteral("HDMI-A-1"));
	const QVariantMap back = reloaded.outputConfig(QStringLiteral("HDMI-A-1"));
	QCOMPARE(back.value(QStringLiteral("width")).toInt(), 2560);
	QCOMPARE(back.value(QStringLiteral("height")).toInt(), 1440);
	QCOMPARE(back.value(QStringLiteral("refresh")).toInt(), 60000);
	QCOMPARE(back.value(QStringLiteral("scale")).toDouble(), 1.5);
	QCOMPARE(back.value(QStringLiteral("transform")).toUInt(), 1u);
	QCOMPARE(back.value(QStringLiteral("x")).toInt(), 1920);
	QCOMPARE(back.value(QStringLiteral("y")).toInt(), 0);
	QCOMPARE(back.value(QStringLiteral("enabled")).toBool(), true);
	QCOMPARE(back.value(QStringLiteral("auto_rotate")).toBool(), false);
}

void SettingsStoreTest::partialMerge() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	store.updateOutputConfig(QStringLiteral("eDP-1"),
		QVariantMap{{QStringLiteral("width"), 1920},
			{QStringLiteral("height"), 1080}});
	store.updateOutputConfig(QStringLiteral("eDP-1"),
		QVariantMap{{QStringLiteral("scale"), 2.0}});
	const QVariantMap merged = store.outputConfig(QStringLiteral("eDP-1"));
	QCOMPARE(merged.value(QStringLiteral("width")).toInt(), 1920);
	QCOMPARE(merged.value(QStringLiteral("height")).toInt(), 1080);
	QCOMPARE(merged.value(QStringLiteral("scale")).toDouble(), 2.0);
	QVERIFY(!merged.contains(QStringLiteral("transform")));
}

void SettingsStoreTest::missingFileLoadsEmpty() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("does-not-exist.json"))};
	QVERIFY(store.load());
	QVERIFY(store.primary().isEmpty());
	QVERIFY(store.configuredOutputs().isEmpty());
}

void SettingsStoreTest::autoRotateOutputs() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	store.updateOutputConfig(QStringLiteral("eDP-1"),
		QVariantMap{{QStringLiteral("auto_rotate"), true}});
	store.updateOutputConfig(QStringLiteral("HDMI-A-1"),
		QVariantMap{{QStringLiteral("auto_rotate"), false}});
	QCOMPARE(store.autoRotateOutputs(), QStringList{QStringLiteral("eDP-1")});
}

QTEST_MAIN(SettingsStoreTest)

#include "SettingsStoreTest.moc"
