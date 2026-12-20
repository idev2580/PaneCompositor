#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/ShellService.hpp"

#include <QTemporaryDir>
#include <QtTest>

using pane::daemon::SettingsStore;
using pane::daemon::ShellService;

// Exercises the shell policy endpoint directly (no D-Bus needed): valid
// values are stored, invalid ones are rejected without changes.
class ShellServiceTest : public QObject {
	Q_OBJECT

private slots:
	void defaults();
	void roundTrip();
	void rejectsInvalid();
};

void ShellServiceTest::defaults() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	QVERIFY(store.load());
	ShellService service{&store};
	QCOMPARE(service.GetBarPosition(), QStringLiteral("top"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("primary"));
	QCOMPARE(service.GetColorScheme(), QStringLiteral("dark"));
	QCOMPARE(service.GetMainColor(), QStringLiteral("purple"));
}

void ShellServiceTest::roundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	ShellService service{&store};
	QVERIFY(service.SetBarPosition(QStringLiteral("bottom")));
	QVERIFY(service.SetBarMonitors(QStringLiteral("all")));
	QSignalSpy schemeChanged{&service, &ShellService::ColorSchemeChanged};
	QVERIFY(service.SetColorScheme(QStringLiteral("light")));
	QCOMPARE(schemeChanged.count(), 1);
	QSignalSpy colorChanged{&service, &ShellService::MainColorChanged};
	QVERIFY(service.SetMainColor(QStringLiteral("blue")));
	QCOMPARE(colorChanged.count(), 1);
	QCOMPARE(service.GetMainColor(), QStringLiteral("blue"));
	QCOMPARE(service.GetBarPosition(), QStringLiteral("bottom"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("all"));
	QCOMPARE(service.GetColorScheme(), QStringLiteral("light"));
	// Setting the stored value again is accepted without a change signal.
	QVERIFY(service.SetColorScheme(QStringLiteral("light")));
	QCOMPARE(schemeChanged.count(), 1);
	QVERIFY(service.SetMainColor(QStringLiteral("blue")));
	QCOMPARE(colorChanged.count(), 1);

	SettingsStore reloaded{path};
	QVERIFY(reloaded.load());
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("bar_position"))
				 .toString(),
		QStringLiteral("bottom"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("bar_monitors"))
				 .toString(),
		QStringLiteral("all"));
	QCOMPARE(reloaded.shellConfig()
				 .value(QStringLiteral("color_scheme"))
				 .toString(),
		QStringLiteral("light"));
	ShellService reloadedService{&reloaded};
	QCOMPARE(reloadedService.GetColorScheme(), QStringLiteral("light"));
	QCOMPARE(reloadedService.GetMainColor(), QStringLiteral("blue"));
}

void ShellServiceTest::rejectsInvalid() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	ShellService service{&store};
	QVERIFY(!service.SetBarPosition(QStringLiteral("sideways")));
	QVERIFY(!service.SetBarMonitors(QStringLiteral("secondary")));
	QVERIFY(!service.SetColorScheme(QStringLiteral("purple")));
	QVERIFY(!service.SetMainColor(QStringLiteral("dark")));
	QCOMPARE(service.GetMainColor(), QStringLiteral("purple"));
	QCOMPARE(service.GetBarPosition(), QStringLiteral("top"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("primary"));
	QCOMPARE(service.GetColorScheme(), QStringLiteral("dark"));
	QVERIFY(store.shellConfig().isEmpty());
	// A hand-edited unknown value reads as the default.
	store.updateShellConfig(
		QVariantMap{{QStringLiteral("color_scheme"), QStringLiteral("neon")}});
	QCOMPARE(service.GetColorScheme(), QStringLiteral("dark"));
	store.updateShellConfig(
		QVariantMap{{QStringLiteral("main_color"), QStringLiteral("green")}});
	QCOMPARE(service.GetMainColor(), QStringLiteral("purple"));
	// Setting the default over an unknown stored value replaces it and
	// announces the change, although the value read back was already the
	// default.
	QSignalSpy schemeChanged{&service, &ShellService::ColorSchemeChanged};
	QVERIFY(service.SetColorScheme(QStringLiteral("dark")));
	QCOMPARE(schemeChanged.count(), 1);
	QCOMPARE(store.shellConfig().value(QStringLiteral("color_scheme")).toString(),
		QStringLiteral("dark"));
	QSignalSpy colorChanged{&service, &ShellService::MainColorChanged};
	QVERIFY(service.SetMainColor(QStringLiteral("purple")));
	QCOMPARE(colorChanged.count(), 1);
	QCOMPARE(store.shellConfig().value(QStringLiteral("main_color")).toString(),
		QStringLiteral("purple"));
}

QTEST_MAIN(ShellServiceTest)

#include "ShellServiceTest.moc"
