// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/LockController.hpp"
#include "pane/lockscreen/PamCheck.hpp"
#include "pane/lockscreen/PinHash.hpp"

#include <QClipboard>
#include <QDBusConnection>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// Test-only replacements. Never send simulated login attempts to host PAM.
namespace pane::lockscreen {
QByteArray currentUserName(bool) { return "Demo"; }
bool checkPassword(const QByteArray& password, bool refresh) {
	return refresh && password == QStringLiteral("Az1 !").toUtf8();
}
}

class Battery : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Battery")
public:
	int level = 72;
public Q_SLOTS:
	QVariantMap GetState() { return {{"present", level >= 0}, {"percentage", level}}; }
Q_SIGNALS:
	void StateChanged();
};

class Shell : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Shell")
public:
	QString path;
public Q_SLOTS:
	QString GetWallpaperType() { return path.isEmpty() ? "color" : "image"; }
	QString GetWallpaperColor() { return "#143354"; }
	QString GetWallpaperFit() { return "cover"; }
	QString GetWallpaperPath() { return path; }
Q_SIGNALS:
	void WallpaperChanged();
};

static QQuickItem* findKey(QQuickItem* item, const QString& name) {
	if (item->objectName() == name) return item;
	for (auto* child : item->childItems()) {
		if (auto* key = findKey(child, name)) return key;
	}
	return nullptr;
}

class LockScreenTest : public QObject {
	Q_OBJECT
private Q_SLOTS:
	void touchLogin() {
		using namespace pane::lockscreen;
		QTemporaryDir home;
		QVERIFY(home.isValid());
		qputenv("HOME", home.path().toUtf8());
		qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
		QVERIFY(writePinHash(hashPin("2468")));

		const bool withBus = qEnvironmentVariableIntValue("LOCK_TEST_BUS") == 1;
		Battery battery;
		Shell shell;
		if (withBus) {
			auto bus = QDBusConnection::sessionBus();
			const auto flags = QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals;
			QVERIFY(bus.registerService("org.pane.Settings"));
			QVERIFY(bus.registerObject("/org/pane/Settings/Battery", &battery, flags));
			QVERIFY(bus.registerObject("/org/pane/Settings/Shell", &shell, flags));
		}


		LockController controller;
		QSignalSpy unlock(&controller, &LockController::unlockRequested);
		QQuickView view;
		view.setResizeMode(QQuickView::SizeRootObjectToView);
		view.resize(1280, 800);
		view.setInitialProperties({{"controller", QVariant::fromValue(&controller)}});
		view.setSource(QUrl::fromLocalFile(QDir::current().absoluteFilePath("ui/LockScreen.qml")));
		QCOMPARE(view.status(), QQuickView::Ready);
		view.show();
		QVERIFY(QTest::qWaitForWindowExposed(&view));
		auto* root = view.rootObject();
		auto* device = QTest::createTouchDevice();
		auto tap = [&](const QString& name) {
			QTest::qWait(16); // Settle layout changes before mapping the next touch.
			auto* key = findKey(root, name);
			QVERIFY2(key && key->isVisible(), qPrintable(name));
			const auto pos = key->mapToScene(key->boundingRect().center()).toPoint();
			QTest::touchEvent(&view, device).press(0, pos).commit();
			QTest::touchEvent(&view, device).release(0, pos).commit();
		};
		auto capture = [&](const QString& name) {
			if (!qEnvironmentVariableIsSet("LOCK_TEST_SHOTS")) return;
			QTest::qWait(150);
			QVERIFY(view.grabWindow().save(qEnvironmentVariable("LOCK_TEST_SHOTS") + "/" + name));
		};

		if (withBus) {
			QTRY_COMPARE(root->property("battery").toInt(), 72);
			QTRY_COMPARE(root->property("color").value<QColor>(), QColor("#143354"));
			shell.path = qEnvironmentVariable("LOCK_TEST_IMAGE", home.filePath("test.png"));
			if (!qEnvironmentVariableIsSet("LOCK_TEST_IMAGE")) {
				QImage image(32, 32, QImage::Format_RGB32);
				image.fill(Qt::blue);
				QVERIFY(image.save(shell.path));
			}
			Q_EMIT shell.WallpaperChanged();
			QTRY_COMPARE(root->findChild<QObject*>("lockWallpaper")->property("status").toInt(), 1);
		}
		QCOMPARE(controller.mode(), "pin");
		capture("pin.png");
		for (int i = 0; i < 4; ++i) tap("padKey1");
		tap("lockSubmit");
		QTRY_COMPARE(controller.attempt(), 1);
		QCOMPARE(unlock.count(), 0);
		QVERIFY(!controller.error().isEmpty());
		QCOMPARE(root->property("secret").toString(), "");
		if (withBus) {
			battery.level = 71;
			Q_EMIT battery.StateChanged();
			QTRY_COMPARE(root->property("battery").toInt(), 71);
		}
		tap("lockModeSwitch");
		QCOMPARE(controller.mode(), "password");
		capture("password.png");
		tap("keya");
		QCOMPARE(findKey(root, "lockField")->property("text").toString(), QStringLiteral("●"));
		tap("lockModeSwitch");
		QCOMPARE(root->property("secret").toString(), "");
		tap("lockModeSwitch");
		QGuiApplication::clipboard()->setText("unchanged");
		QTest::keyClick(&view, Qt::Key_V, Qt::ControlModifier);
		QCOMPARE(root->property("secret").toString(), "");
		QTest::keyClick(&view, Qt::Key_A);
		QCOMPARE(root->property("secret").toString(), "a");
		tap("lockShowPassword");
		QCOMPARE(findKey(root, "lockField")->property("text").toString(), QStringLiteral("●"));
		QTest::keyClick(&view, Qt::Key_C, Qt::ControlModifier);
		QCOMPARE(QGuiApplication::clipboard()->text(), "unchanged");
		tap("enter");
		QTRY_COMPARE(controller.attempt(), 2);
		QCOMPARE(unlock.count(), 0);
		QVERIFY(!controller.error().isEmpty());
		QCOMPARE(root->property("secret").toString(), "");
		QVERIFY(!root->findChild<QObject*>("lockShowPassword")->property("pressed").toBool());
		view.resize(800, 1280);
		QTest::qWait(100);
		capture("failure.png");
		for (auto name : {"shift", "keya", "keyz", "key1", "key2", "erase", "space", "shift", "key1"})
			tap(name);
		QCOMPARE(root->property("secret").toString(), "Az1 !");
		tap("enter");
		QTRY_COMPARE(unlock.count(), 1);
		if (withBus) {
			battery.level = -1;
			Q_EMIT battery.StateChanged();
			QTRY_VERIFY(!root->findChild<QQuickItem*>("lockBattery")->isVisible());
			capture("absent.png");
			battery.level = 0;
			Q_EMIT battery.StateChanged();
			QTRY_COMPARE(root->property("battery").toInt(), 0);
			QVERIFY(root->findChild<QQuickItem*>("lockBattery")->isVisible());
		}
		tap("lockModeSwitch");
		for (auto digit : {"2", "4", "6", "8"}) tap(QString("padKey") + digit);
		tap("lockSubmit");
		QTRY_COMPARE(unlock.count(), 2);
	}
};

QTEST_MAIN(LockScreenTest)
#include "LockScreenTest.moc"
