// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include <QQuickView>
#include <QQuickItem>
#include <QQmlComponent>
#include <QStyleHints>
#include <QtTest>

class ClickAreaTest : public QObject {
    Q_OBJECT
    QPointingDevice* device = QTest::createTouchDevice();
    std::unique_ptr<QQuickView> view;
    QQuickItem* root = nullptr;
    QQuickItem* item(const char* name) const { return root->findChild<QQuickItem*>(name); }
    QPoint center(const char* name) const {
        auto* target = item(name);
        return target->mapToScene(target->boundingRect().center()).toPoint();
    }
    int count(const char* name) const { return root->property(name).toInt(); }
    void press(QPoint p) { QTest::touchEvent(view.get(), device).press(0, p, view.get()); }
    void release(QPoint p) { QTest::touchEvent(view.get(), device).release(0, p, view.get()); }
    void tap(QPoint p) { press(p); release(p); }
    void move(QPoint p) {
        QTest::touchEvent(view.get(), device).move(0, p, view.get());
        QTest::qWait(25);
    }
    void hold(QPoint p) {
        press(p);
        QTest::qWait(QGuiApplication::styleHints()->mousePressAndHoldInterval() + 60);
    }
    void mouseEcho(QPoint p, const QPointingDevice* source) {
        for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
            QMouseEvent event(type, p, p, view->mapToGlobal(p), Qt::LeftButton,
                type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton,
                Qt::NoModifier, Qt::MouseEventSynthesizedByQt, source);
            QCoreApplication::sendEvent(view.get(), &event);
        }
    }
private slots:
    void init() {
        view = std::make_unique<QQuickView>();
        QQmlComponent component(view->engine());
        component.setData(R"(
import QtQuick
import QtQuick.Controls
import Pane.Input 1.0
Item {
    id: root; width: 360; height: 320
    property int leftCount: 0; property int rightCount: 0; property int middle: 0
    property int toggles: 0; property int modified: 0; property int moves: 0
    property int starts: 0; property int finishes: 0; property int cancels: 0
    property int repeats: 0
    TextField { width: 120; height: 60; text: "behind the button" }
    MouseArea {
        x: 280; width: 80; height: 60
        onPressed: ++root.repeats
        ClickArea {
            objectName: "key"; anchors.fill: parent; mode: ClickArea.TouchOnly
            onClicked: button => { if (button === Qt.LeftButton) ++root.leftCount }
        }
    }
    Button {
        id: button; objectName: "button"; width: 120; height: 60; checkable: true
        onClicked: ++root.leftCount
        ClickArea {
            objectName: "area"; anchors.fill: parent; target: button; middleEnabled: true
            onContextRequested: ++root.rightCount
            onMiddleClicked: ++root.middle
        }
    }
    ClickArea {
        objectName: "second"; activeFocusOnTab: true; x: 140; width: 120; height: 60; mode: ClickArea.Reorder
        onClicked: button => button === Qt.LeftButton ? ++root.leftCount : ++root.rightCount
        onReorderStarted: ++root.starts
        onReorderMoved: ++root.moves
        onReorderCanceled: ++root.cancels
        onReorderFinished: ++root.finishes
    }
    ComboBox {
        id: combo; objectName: "combo"; y: 70; width: 120; height: 60
        model: ["one", "two"]
        ClickArea { anchors.fill: parent; target: combo; mode: ClickArea.Combo }
    }
    SpinBox {
        id: spin; objectName: "spin"; x: 140; y: 70; width: 200; height: 60; value: 4
        onValueModified: ++root.modified
        ClickArea { parent: spin.up.indicator; objectName: "up"; anchors.fill: parent; target: spin; mode: ClickArea.SpinUp }
        ClickArea { parent: spin.down.indicator; objectName: "down"; anchors.fill: parent; target: spin; mode: ClickArea.SpinDown }
    }
    Flickable {
        objectName: "scroll"; y: 140; width: 340; height: 180; contentHeight: 800; clip: true
        Switch {
            id: toggle; width: 240; height: 100; y: 60; objectName: "toggle"
            onToggled: ++root.toggles
            indicator: Rectangle { x: 20; y: 10; width: 140; height: 80; objectName: "indicator" }
            ClickArea { anchors.fill: parent; objectName: "drag"; target: toggle; mode: ClickArea.Switch }
        }
    }
})", QUrl());
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        auto* object = component.create();
        QVERIFY2(object, qPrintable(component.errorString()));
        view->setContent(QUrl(), &component, object);
        root = view->rootObject();
        view->setPosition(103, 97);
        view->show();
        QVERIFY(QTest::qWaitForWindowExposed(view.get()));
    }
    void cleanup() { view.reset(); }
    void button() {
        const auto p = center("area");
        tap(p);
        QCOMPARE(count("leftCount"), 1);
        QVERIFY(item("button")->property("checked").toBool());
        hold(p);
        QCOMPARE(count("rightCount"), 1);
        release(p);
        QCOMPARE(count("leftCount"), 1);
        QCOMPARE(count("rightCount"), 1);
        for (auto b : {Qt::LeftButton, Qt::RightButton, Qt::MiddleButton})
            QTest::mouseClick(view.get(), b, Qt::NoModifier, p);
        QCOMPARE(count("leftCount"), 2);
        QCOMPARE(count("rightCount"), 2);
        QCOMPARE(count("middle"), 1);
        item("button")->forceActiveFocus();
        QTest::keyClick(view.get(), Qt::Key_Space);
        QCOMPARE(count("leftCount"), 3);
    }
    void cancel() {
        const auto p = center("area");
        press(p);
        item("button")->setEnabled(false);
        item("button")->setEnabled(true);
        release(p);
        press(p);
        item("area")->setVisible(false);
        item("area")->setVisible(true);
        release(p);
        press(p);
        QTouchEvent cancelEvent(QEvent::TouchCancel, device);
        QCoreApplication::sendEvent(view.get(), &cancelEvent);
        release(p);
        QCOMPARE(count("leftCount"), 0);
        tap(p);
        QCOMPARE(count("leftCount"), 1);
    }
    void rightClickOverEditor() {
        const auto p = center("area");
        QTest::mousePress(view.get(), Qt::RightButton, Qt::NoModifier, p);
        QContextMenuEvent context(QContextMenuEvent::Mouse, p, view->mapToGlobal(p));
        context.ignore();
        QCoreApplication::sendEvent(view.get(), &context);
        QTest::mouseRelease(view.get(), Qt::RightButton, Qt::NoModifier, p);
        QCOMPARE(count("rightCount"), 1);
        QCOMPARE(count("leftCount"), 0);
        tap(p);
        QCOMPARE(count("leftCount"), 1);
    }
    void holdReservesContact() {
        auto* area = item("area");
        const auto p = center("area"), q = p + QPoint(50, 0);
        press(p);
        QVERIFY(!area->keepTouchGrab());
        move(q);
        release(q);
        QCOMPARE(count("leftCount"), 0);
        hold(p);
        QCOMPARE(count("rightCount"), 1);
        QVERIFY(!area->property("pressed").toBool());
        QVERIFY(area->property("holdCommitted").toBool());
        QVERIFY(area->keepTouchGrab());
        move(q);
        QVERIFY(area->keepTouchGrab());
        release(q);
        QVERIFY(!area->keepTouchGrab());
        QVERIFY(!area->property("holdCommitted").toBool());
        tap(p);
        QCOMPARE(count("leftCount"), 1);
        QCOMPARE(count("rightCount"), 1);
        hold(p);
        QTouchEvent cancelEvent(QEvent::TouchCancel, device);
        QCoreApplication::sendEvent(view.get(), &cancelEvent);
        QVERIFY(!area->keepTouchGrab());
        QVERIFY(!area->property("holdCommitted").toBool());
        release(p);
        QCOMPARE(count("rightCount"), 2);
        QCOMPARE(count("leftCount"), 1);
    }
    void targetChange() {
        const auto p = center("second");
        auto* area = item("second");
        auto* button = item("button");
        QVERIFY(area->setProperty("target", QVariant::fromValue(button)));
        press(p);
        QVERIFY(area->property("pressed").toBool());
        QVERIFY(area->setProperty("target", QVariant::fromValue(item("toggle"))));
        release(p);
        QCOMPARE(count("toggles"), 0);
        QVERIFY(area->setProperty("target", QVariant::fromValue(button)));
        press(p);
        delete button;
        QVERIFY(!area->property("pressed").toBool());
        release(p);
        QCOMPARE(count("leftCount"), 0);
        QCOMPARE(count("rightCount"), 0);
    }
    void delayedTimeout() {
        const auto p = center("area");
        press(p);
        // Deliberately block timer delivery until release.
        QTest::qSleep(QGuiApplication::styleHints()->mousePressAndHoldInterval() + 20);
        release(p);
        QCOMPARE(count("rightCount"), 1);
        QCOMPARE(count("leftCount"), 0);
    }
    void touchOnly() {
        const auto p = center("key");
        tap(p);
        QCOMPARE(count("repeats"), 0);
        QCOMPARE(count("leftCount"), 1);
        hold(p); release(p);
        QCOMPARE(count("repeats"), 0);
        QCOMPARE(count("leftCount"), 1);
        mouseEcho(p, device);
        QCOMPARE(count("repeats"), 0);
        QTest::mouseClick(view.get(), Qt::LeftButton, Qt::NoModifier, p);
        QCOMPARE(count("repeats"), 1);
    }
    void canceledTouchMouseEcho_data() {
        QTest::addColumn<bool>("separateDevice");
        QTest::newRow("second-device") << true;
        QTest::newRow("same-device") << false;
    }
    void canceledTouchMouseEcho() {
        QFETCH(bool, separateDevice);
        const auto p = center("key"), q = center("second");
        if (separateDevice) {
            auto* other = QTest::createTouchDevice();
            press(p);
            QTest::touchEvent(view.get(), other).press(0, q, view.get());
            QTest::touchEvent(view.get(), other).release(0, q, view.get());
            release(p);
        } else {
            auto events = QTest::touchEvent(view.get(), device, false);
            events.press(0, p, view.get()).commit();
            events.stationary(0).press(1, q, view.get()).commit();
            events.release(0, p, view.get()).stationary(1).commit();
            events.release(1, q, view.get()).commit();
        }
        QCOMPARE(count("leftCount"), 0);
        QCOMPARE(count("rightCount"), 0);
        QCOMPARE(count("repeats"), 0);
        mouseEcho(p, device);
        QCOMPARE(count("repeats"), 0);
        QTest::mouseClick(view.get(), Qt::LeftButton, Qt::NoModifier, p);
        QCOMPARE(count("repeats"), 1);
        tap(p);
        QCOMPARE(count("leftCount"), 1);
        QCOMPARE(count("repeats"), 1);
    }
    void multiTouch() {
        const auto p = center("area"), q = center("second");
        auto events = QTest::touchEvent(view.get(), device, false);
        events.press(0, p, view.get()).commit();
        events.stationary(0).press(1, q, view.get()).commit();
        events.release(0, p, view.get()).stationary(1).commit();
        events.release(1, q, view.get()).commit();
        QCOMPARE(count("leftCount"), 0);
        tap(q);
        QCOMPARE(count("leftCount"), 1);
    }
    void secondDevice() {
        const auto p = center("area"), q = center("second");
        auto* other = QTest::createTouchDevice();
        press(p);
        QTest::touchEvent(view.get(), other).press(0, q, view.get());
        QTest::touchEvent(view.get(), other).release(0, q, view.get());
        release(p);
        QCOMPARE(count("leftCount"), 0);
        tap(p);
        QCOMPARE(count("leftCount"), 1);
    }
    void nativeControls() {
        tap(center("up"));
        QCOMPARE(item("spin")->property("value").toInt(), 5);
        tap(center("down"));
        QCOMPARE(item("spin")->property("value").toInt(), 4);
        hold(center("up")); release(center("up"));
        QCOMPARE(count("modified"), 2);
        QTest::mouseClick(view.get(), Qt::LeftButton, Qt::NoModifier, center("up"));
        QCOMPARE(count("modified"), 3);
        auto* popup = item("combo")->property("popup").value<QObject*>();
        QVERIFY(popup);
        hold(center("combo")); release(center("combo"));
        QVERIFY(!popup->property("visible").toBool());
        tap(center("combo"));
        QTRY_VERIFY(popup->property("visible").toBool());
        QCOMPARE(item("combo")->property("currentIndex").toInt(), 0);
    }
    void toggle() {
        const auto p = center("indicator") - QPoint(50, 0), q = p + QPoint(100, 0);
        press(p); move(q);
        QVERIFY(item("drag")->property("dragging").toBool());
        QVERIFY(item("drag")->property("previewPosition").toDouble() > .5);
        release(q);
        QCOMPARE(count("toggles"), 1);
        press(q); move(p); move(q); release(q);
        QCOMPARE(count("toggles"), 1);
        tap(q);
        QCOMPARE(count("toggles"), 2);
        hold(p); release(p);
        QCOMPARE(count("toggles"), 2);
        press(p);
        for (int y : {20, 40, 60, 80}) move(p - QPoint(0, y));
        release(p - QPoint(0, 80));
        QTRY_VERIFY(item("scroll")->property("contentY").toDouble() > 0);
        QCOMPARE(count("toggles"), 2);
    }
    void switchCancellation() {
        const auto half = center("indicator");
        const auto p = half - QPoint(50, 0), q = half + QPoint(50, 0);
        press(p); move(q); release(half);
        QCOMPARE(count("toggles"), 0);
        press(p); move(q);
        item("toggle")->setProperty("checked", true);
        QVERIFY(!item("drag")->property("dragging").toBool());
        release(p);
        QCOMPARE(count("toggles"), 0);
        QVERIFY(item("toggle")->property("checked").toBool());
    }
    void reorder() {
        const auto p = center("second"), q = p + QPoint(90, 0);
        hold(p); release(p);
        QCOMPARE(count("rightCount"), 1);
        QCOMPARE(count("cancels"), 1);
        hold(p); move(q); release(q);
        QCOMPARE(count("starts"), 2);
        QVERIFY(count("moves") > 0);
        QCOMPARE(count("finishes"), 1);
        QCOMPARE(count("rightCount"), 1);
        QCOMPARE(count("leftCount"), 0);
    }
};
QTEST_MAIN(ClickAreaTest)
#include "ClickAreaTest.moc"
