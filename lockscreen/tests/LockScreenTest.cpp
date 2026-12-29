// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/lockscreen/LockController.hpp"
#include "pane/lockscreen/PamCheck.hpp"
#include "pane/lockscreen/PinHash.hpp"

#include "../../common/LockWallpaper.hpp"
#include <QClipboard>
#include <QDBusConnection>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickView>
#include <QSignalSpy>
#include <QStyleHints>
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
	QString colorScheme = QStringLiteral("dark");
	QString mainColor = QStringLiteral("purple");
public Q_SLOTS:
	QString GetWallpaperType() { return path.isEmpty() ? "color" : "image"; }
	QString GetWallpaperColor() { return "#143354"; }
	QString GetWallpaperFit() { return "cover"; }
	QString GetWallpaperPath() { return path; }
	QString GetColorScheme() { return colorScheme; }
	QString GetMainColor() { return mainColor; }
Q_SIGNALS:
	void WallpaperChanged();
	void ColorSchemeChanged();
	void MainColorChanged();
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
	void buttons_data() {
		QTest::addColumn<QString>("name");
		QTest::addColumn<bool>("pin");
		QTest::addColumn<bool>("busy");
		auto add = [](const QString& name, bool pin, bool busy = false) {
			const auto tag = (pin ? "pin-" : "password-") + name + (busy ? "-busy" : "");
			QTest::newRow(qPrintable(tag)) << name << pin << busy;
		};
		for (const auto digit : QStringLiteral("0123456789")) add("padKey" + QString(digit), true);
		add("padBackspace", true);
		for (const auto key : QStringLiteral("`1234567890-=qwertyuiop[]\\asdfghjkl;'zxcvbnm,./"))
			add("key" + QString(key), false);
		for (auto name : {"shift", "space", "erase", "enter", "lockShowPassword"}) add(name, false);
		for (bool pin : {false, true}) {
			add("lockModeSwitch", pin);
			add("lockSubmit", pin);
			add("lockSubmit", pin, true);
			add("lockModeSwitch", pin, true);
			add(pin ? "padKey0" : "keya", pin, true);
		}
		add("lockShowPassword", false, true);
	}

	void buttons() {
		QFETCH(QString, name);
		QFETCH(bool, pin);
		QFETCH(bool, busy);
		QQuickView view;
		view.setResizeMode(QQuickView::SizeRootObjectToView);
		view.resize(1280, 960);
		view.setSource(QUrl::fromLocalFile(QDir::current().absoluteFilePath("tests/MockLockForm.qml")));
		QCOMPARE(view.status(), QQuickView::Ready);
		auto* form = view.rootObject();
		auto* mock = form->property("controller").value<QObject*>();
		QVERIFY(mock);
		const QString mode = pin ? "pin" : "password";
		mock->setProperty("mode", mode);
		mock->setProperty("busy", busy);
		view.show();
		QVERIFY(QTest::qWaitForWindowExposed(&view));
		auto* key = findKey(form, name);
		QVERIFY(key && key->isVisible() && key->width() > 2 && key->height() > 2);
		QSignalSpy clicks(key, SIGNAL(clicked()));
		QVERIFY(clicks.isValid());
		QQuickItem* area = nullptr;
		for (auto* child : key->childItems())
			if (child->metaObject()->indexOfSignal("contextRequested()") >= 0) area = child;
		QVERIFY(area);
		QSignalSpy contexts(area, SIGNAL(contextRequested()));
		auto prepare = [&] {
			mock->setProperty("mode", mode);
			QVERIFY(QMetaObject::invokeMethod(form, "reset"));
			form->setProperty("secret", "7");
			form->setProperty("submits", 0);
			form->setProperty("switches", 0);
			clicks.clear();
			contexts.clear();
			view.contentItem()->polish();
			view.update();
			QVERIFY(!view.grabWindow().isNull());
			QCOMPARE(key->isEnabled(), !busy);
		};
		auto check = [&](bool left, bool touch = false) {
			const bool action = left && !busy;
			QCOMPARE(clicks.count(), action ? 1 : 0);
			QCOMPARE(form->property("submits").toInt(), int(action && (name == "lockSubmit" || name == "enter")));
			QCOMPARE(form->property("switches").toInt(), int(action && name == "lockModeSwitch"));
			QString expected = "7";
			if (action) {
				if (name.startsWith("key") || name.startsWith("padKey")) expected += name.right(1);
				if (name == "space") expected += " ";
				if (name == "erase" || name == "padBackspace" || name == "lockModeSwitch") expected.clear();
			}
			QCOMPARE(form->property("secret").toString(), expected);
			if (name == "shift")
				QCOMPARE(findKey(form, "lockPasswordPad")->property("shifted").toBool(), action);
			if (name == "lockShowPassword")
				QCOMPARE(findKey(form, "lockField")->property("text").toString(),
					touch && action ? QStringLiteral("7") : QStringLiteral("●"));
		};
		prepare();
		const auto rect = key->mapRectToScene(key->boundingRect());
		const auto center = rect.center().toPoint();
		const QList<QPoint> points{center, {qRound(rect.left()) + 1, center.y()},
			{qRound(rect.right()) - 1, center.y()}, {center.x(), qRound(rect.top()) + 1},
			{center.x(), qRound(rect.bottom()) - 1}};
		for (int delay : {0, 420}) {
			for (const auto& point : points) {
				prepare();
				QTest::mouseMove(&view, {1, 1});
				QTest::mouseMove(&view, point);
				if (delay) QTest::qWait(delay);
				QTest::mousePress(&view, Qt::LeftButton, {}, point);
				if (name == "lockShowPassword" && !busy)
					QCOMPARE(findKey(form, "lockField")->property("text").toString(), "7");
				QTest::mouseRelease(&view, Qt::LeftButton, {}, point);
				check(true);
				QCOMPARE(contexts.count(), 0);
			}
		}
		prepare();
		QTest::mouseClick(&view, Qt::RightButton, {}, center);
		check(false);
		QCOMPARE(contexts.count(), int(!busy));
		static auto* device = QTest::createTouchDevice();
		for (bool hold : {true, false}) {
			prepare();
			QTest::touchEvent(&view, device).press(0, center).commit();
			check(false);
			if (hold) QTest::qWait(QGuiApplication::styleHints()->mousePressAndHoldInterval() + 80);
			check(false);
			QCOMPARE(contexts.count(), int(hold && !busy));
			QTest::touchEvent(&view, device).release(0, center).commit();
			check(!hold, true);
			QCOMPARE(contexts.count(), int(hold && !busy));
		}
	}

	void passwordPreview() {
		QQuickView view;
		view.setResizeMode(QQuickView::SizeRootObjectToView);
		view.resize(1280, 960);
		view.setSource(QUrl::fromLocalFile(QDir::current().absoluteFilePath("tests/MockLockForm.qml")));
		QCOMPARE(view.status(), QQuickView::Ready);
		auto* form = view.rootObject();
		auto* mock = form->property("controller").value<QObject*>();
		QVERIFY(mock);
		mock->setProperty("mode", "password");
		form->setProperty("secret", "7");
		view.show();
		QVERIFY(QTest::qWaitForWindowExposed(&view));
		QTRY_VERIFY(form->hasActiveFocus());
		auto* eye = findKey(form, "lockShowPassword");
		auto* field = findKey(form, "lockField");
		QVERIFY(eye && field);
		const auto center = eye->mapToScene(eye->boundingRect().center()).toPoint();
		const auto text = [&] { return field->property("text").toString(); };
		const QString masked = QStringLiteral("●");
		auto* device = QTest::createTouchDevice();
		auto tap = [&] {
			QTest::touchEvent(&view, device).press(0, center).commit();
			QCOMPARE(text(), masked);
			QTest::touchEvent(&view, device).release(0, center).commit();
			QCOMPARE(text(), "7");
		};
		tap();
		QTest::qWait(200);
		QCOMPARE(text(), "7");
		QTRY_COMPARE_WITH_TIMEOUT(text(), masked, 1100);
		tap();
		QTest::mousePress(&view, Qt::RightButton, {}, center);
		QCOMPARE(text(), masked);
		QTest::mouseRelease(&view, Qt::RightButton, {}, center);
		QCOMPARE(text(), masked);
		tap();
		QTest::touchEvent(&view, device).press(0, center).commit();
		QTest::touchEvent(&view, device).move(0, {1, 1}).commit();
		QTest::touchEvent(&view, device).release(0, center).commit();
		QCOMPARE(text(), masked);
		QTest::mousePress(&view, Qt::LeftButton, {}, center);
		QCOMPARE(text(), "7");
		QTest::mouseMove(&view, {1, 1});
		QTRY_COMPARE(text(), masked);
		QTest::mouseRelease(&view, Qt::LeftButton, {}, center);
		QCOMPARE(text(), masked);
		tap();
		form->setFocus(false);
		QCOMPARE(text(), masked);
		form->forceActiveFocus();
		QCOMPARE(text(), masked);
		tap();
		form->setVisible(false);
		form->setVisible(true);
		QCOMPARE(text(), masked);
		tap();
		QTest::keyClick(&view, Qt::Key_A);
		QCOMPARE(text(), masked + masked);
	}

	void privateWallpaper() {
		using namespace pane::lockWallpaper;
		QTemporaryDir runtime;
		QVERIFY(runtime.isValid());
		qputenv("XDG_RUNTIME_DIR", runtime.path().toUtf8());
		const auto dir = directory(true);
		QVERIFY(privatePath(dir, S_IFDIR | 0700));
		const auto source = runtime.filePath("wall.png");
		QImage image(320, 240, QImage::Format_RGB32);
		image.fill(Qt::blue);
		QVERIFY(image.save(source));
		const QSize size(128, 80);
		const auto path = prepare(source, "cover", size);
		QVERIFY(available(path));
		QCOMPARE(QImage(path).size(), size);
		QCOMPARE(prepare(source, "cover", size), path);
		QVERIFY(pathFor(source, "contain", size) != path);
		QVERIFY(pathFor(source, "cover", size.transposed()) != path);
		QVERIFY(pathFor(source, "tile", size).isEmpty());
		QVERIFY(pathFor(source, "center", size).isEmpty());
		QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::ReadOther));
		QVERIFY(!available(path));
		image.fill(Qt::red);
		QVERIFY(image.save(source));
		QVERIFY(pathFor(source, "cover", size) != path);
		QVERIFY(QFile::remove(source));
		QVERIFY(pathFor(source, "cover", size).isEmpty());
		QVERIFY(QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner |
			QFile::ExeOwner | QFile::ExeOther));
		QVERIFY(directory(false).isEmpty());
	}

	void delayedSettings() {
		QTemporaryDir home;
		QVERIFY(home.isValid());
		qputenv("HOME", home.path().toUtf8());
		qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
		pane::lockscreen::LockController controller;
		QSignalSpy unlock(&controller, &pane::lockscreen::LockController::unlockRequested);
		QQuickView view;
		view.setResizeMode(QQuickView::SizeRootObjectToView);
		view.resize(1280, 800);
		view.setInitialProperties({{"controller", QVariant::fromValue(&controller)}});
		view.setSource(QUrl::fromLocalFile(QDir::current().absoluteFilePath("ui/LockScreen.qml")));
		QCOMPARE(view.status(), QQuickView::Ready);
		auto* window = view.rootObject();
		// Hold the settings snapshot empty until the deadline has elapsed.
		QVERIFY(QQmlProperty::write(window, "wallpaper", QVariantMap{}));
		QVERIFY(QMetaObject::invokeMethod(window, "prepare"));
		QTRY_VERIFY_WITH_TIMEOUT(view.isVisible(), 2000);
		QVERIFY(window->property("timedOut").toBool());
		QVERIFY(QQmlProperty::write(window, "wallpaper", QVariantMap{{"Type", "color"}, {"Color", "#ffffff"}}));
		QCOMPARE(window->property("color").value<QColor>(), QColor("#17122b"));
		QTest::keyClick(&view, Qt::Key_A);
		auto* form = window->findChild<QQuickItem*>("lockForm");
		QVERIFY(form);
		QCOMPARE(form->property("secret").toString(), "a");
		QCOMPARE(unlock.count(), 0);
	}

	void touchLogin() {
		using namespace pane::lockscreen;
		QTemporaryDir home;
		QVERIFY(home.isValid());
		qputenv("HOME", home.path().toUtf8());
		qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
		QVERIFY(writePinHash(hashPin("2468")));
		qputenv("XDG_RUNTIME_DIR", home.path().toUtf8());
		QString prepared;

		const bool withBus = qEnvironmentVariableIntValue("LOCK_TEST_BUS") == 1;
		Battery battery;
		Shell shell;
		if (withBus) {
			auto bus = QDBusConnection::sessionBus();
			const auto flags = QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals;
			QVERIFY(bus.registerService("org.pane.Settings"));
			QVERIFY(bus.registerObject("/org/pane/Settings/Battery", &battery, flags));
			QVERIFY(bus.registerObject("/org/pane/Settings/Shell", &shell, flags));
			shell.path = qEnvironmentVariable("LOCK_TEST_IMAGE", home.filePath("test.png"));
			if (!qEnvironmentVariableIsSet("LOCK_TEST_IMAGE")) {
				QImage image(2560, 1600, QImage::Format_RGB32);
				image.fill(Qt::blue);
				QVERIFY(image.save(shell.path));
				QVERIFY(!pane::lockWallpaper::directory(true).isEmpty());
				prepared = pane::lockWallpaper::prepare(shell.path, "cover", QSize(1280, 800));
				QVERIFY(pane::lockWallpaper::available(prepared));
			}
		}
		LockController controller;
		QSignalSpy unlock(&controller, &LockController::unlockRequested);
		QQuickView view;
		view.setResizeMode(QQuickView::SizeRootObjectToView);
		view.resize(1280, 800);
		view.setInitialProperties({{"controller", QVariant::fromValue(&controller)}});
		view.setSource(QUrl::fromLocalFile(QDir::current().absoluteFilePath("ui/LockScreen.qml")));
		QCOMPARE(view.status(), QQuickView::Ready);
		auto* window = view.rootObject();
		auto* background = window->findChild<QObject*>("lockWallpaper");
		QVERIFY(background);
		int firstStatus = -1;
		connect(&view, &QQuickWindow::frameSwapped, &view, [&] {
			if (firstStatus < 0) firstStatus = background->property("status").toInt();
		});
		QVERIFY(QMetaObject::invokeMethod(window, "prepare"));
		QVERIFY(QTest::qWaitForWindowExposed(&view));
		QTRY_COMPARE(firstStatus, withBus ? 1 : 0);
		auto* root = window->findChild<QQuickItem*>("lockForm");
		QVERIFY(root);
		QTest::keyClick(&view, Qt::Key_1);
		QCOMPARE(root->property("secret").toString(), "1");
		QTest::keyClick(&view, Qt::Key_Escape);
		QCOMPARE(root->property("secret").toString(), "");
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
			QCOMPARE(window->property("color").value<QColor>(), QColor("#143354"));
			QCOMPARE(background->property("sourceSize").toSize(), view.size());
			if (!prepared.isEmpty()) {
				QCOMPARE(background->property("source").toUrl().toLocalFile(), prepared);
				QVERIFY(view.grabWindow().pixelColor(5, 5).blue() > 140);
				QImage replacement(1280, 800, QImage::Format_RGB32);
				replacement.fill(Qt::red);
				QVERIFY(replacement.save(shell.path));
				QTRY_COMPARE(background->property("source").toUrl().toLocalFile(), shell.path);
				QTRY_VERIFY(view.grabWindow().pixelColor(5, 5).red() > 140);
				QVERIFY(QFile::remove(shell.path));
				QTRY_COMPARE(background->property("status").toInt(), 0);
				QCOMPARE(unlock.count(), 0);
			}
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
			shell.path = home.filePath("missing.png");
			Q_EMIT shell.WallpaperChanged();
			QTRY_COMPARE(background->property("status").toInt(), 0);
			QCOMPARE(window->property("color").value<QColor>(), QColor("#143354"));
			QCOMPARE(unlock.count(), 0);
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
		QCOMPARE(findKey(root, "lockField")->property("text").toString(), "a");
		QTest::keyClick(&view, Qt::Key_C, Qt::ControlModifier);
		QCOMPARE(findKey(root, "lockField")->property("text").toString(), QStringLiteral("●"));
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

			// Switch theme dynamically from dark-purple -> light-blue.
			auto* inputBox = root->findChild<QQuickItem*>("lockInputBox");
			auto* submitBtn = root->findChild<QQuickItem*>("lockSubmit");
			QVERIFY(inputBox && submitBtn);
			QCOMPARE(inputBox->property("color").value<QColor>(), QColor("#2a2150"));
			QCOMPARE(submitBtn->property("fill").value<QColor>(), QColor("#7c3aed"));
			shell.colorScheme = QStringLiteral("light");
			shell.mainColor = QStringLiteral("blue");
			Q_EMIT shell.ColorSchemeChanged();
			Q_EMIT shell.MainColorChanged();
			QTRY_COMPARE(inputBox->property("color").value<QColor>(), QColor("#dfe9ff"));
			QTRY_COMPARE(submitBtn->property("fill").value<QColor>(), QColor("#2563eb"));
			capture("password-light-blue.png");
			// Restore default dark-purple.
			shell.colorScheme = QStringLiteral("dark");
			shell.mainColor = QStringLiteral("purple");
			Q_EMIT shell.ColorSchemeChanged();
			Q_EMIT shell.MainColorChanged();
			QTRY_COMPARE(inputBox->property("color").value<QColor>(), QColor("#2a2150"));
			QTRY_COMPARE(submitBtn->property("fill").value<QColor>(), QColor("#7c3aed"));
		}
		tap("lockModeSwitch");
		if (withBus) {
			// Verify and capture all 4 Theme.qml combinations in PIN mode.
			auto* inputBox = root->findChild<QQuickItem*>("lockInputBox");
			auto* submitBtn = root->findChild<QQuickItem*>("lockSubmit");
			QVERIFY(inputBox && submitBtn);
			struct Combo {
				const char* scheme;
				const char* color;
				const char* surface;
				const char* accent;
				const char* shot;
			};
			const Combo combos[] = {
				{"dark", "purple", "#2a2150", "#7c3aed", "lock-dark-purple.png"},
				{"dark", "blue", "#1a2a52", "#2563eb", "lock-dark-blue.png"},
				{"light", "purple", "#e8e0ff", "#7c3aed", "lock-light-purple.png"},
				{"light", "blue", "#dfe9ff", "#2563eb", "lock-light-blue.png"},
			};
			for (const auto& c : combos) {
				shell.colorScheme = QString::fromLatin1(c.scheme);
				shell.mainColor = QString::fromLatin1(c.color);
				Q_EMIT shell.ColorSchemeChanged();
				Q_EMIT shell.MainColorChanged();
				QTRY_COMPARE(inputBox->property("color").value<QColor>(), QColor(c.surface));
				QTRY_COMPARE(submitBtn->property("fill").value<QColor>(), QColor(c.accent));
				capture(c.shot);
			}
			// Restore default dark-purple.
			shell.colorScheme = QStringLiteral("dark");
			shell.mainColor = QStringLiteral("purple");
			Q_EMIT shell.ColorSchemeChanged();
			Q_EMIT shell.MainColorChanged();
			QTRY_COMPARE(inputBox->property("color").value<QColor>(), QColor("#2a2150"));
			QTRY_COMPARE(submitBtn->property("fill").value<QColor>(), QColor("#7c3aed"));
		}
		for (auto digit : {"2", "4", "6", "8"}) tap(QString("padKey") + digit);
		tap("lockSubmit");
		QTRY_COMPARE(unlock.count(), 2);
	}
};

QTEST_MAIN(LockScreenTest)
#include "LockScreenTest.moc"
