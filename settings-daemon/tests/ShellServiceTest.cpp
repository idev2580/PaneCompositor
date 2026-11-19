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
}

void ShellServiceTest::roundTrip() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	const QString path = dir.filePath(QStringLiteral("display-settings.json"));
	SettingsStore store{path};
	ShellService service{&store};
	QVERIFY(service.SetBarPosition(QStringLiteral("bottom")));
	QVERIFY(service.SetBarMonitors(QStringLiteral("all")));
	QCOMPARE(service.GetBarPosition(), QStringLiteral("bottom"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("all"));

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
}

void ShellServiceTest::rejectsInvalid() {
	const QTemporaryDir dir;
	QVERIFY(dir.isValid());
	SettingsStore store{dir.filePath(QStringLiteral("display-settings.json"))};
	ShellService service{&store};
	QVERIFY(!service.SetBarPosition(QStringLiteral("sideways")));
	QVERIFY(!service.SetBarMonitors(QStringLiteral("secondary")));
	QCOMPARE(service.GetBarPosition(), QStringLiteral("top"));
	QCOMPARE(service.GetBarMonitors(), QStringLiteral("primary"));
	QVERIFY(store.shellConfig().isEmpty());
}

QTEST_MAIN(ShellServiceTest)

#include "ShellServiceTest.moc"
