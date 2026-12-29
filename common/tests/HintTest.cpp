// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "../HintReserve.hpp"
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>

class HintTest final : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void placement() {
        const QRectF output{0, 0, 320, 480}, reserved{0, 440, 320, 40};
        const QRectF source{0, 100, 30, 40};
        QList<QRectF> obstacles;
        for (const auto expected : {QRectF(0, 66, 120, 30), QRectF(0, 144, 120, 30),
                                    QRectF(34, 105, 120, 30), reserved}) {
            const auto result = pane::placeHint(output, output, reserved, source, obstacles, {120, 30});
            QCOMPARE(result.rect, expected);
            obstacles.append(expected);
        }
        QVERIFY(pane::placeHint(output, output, reserved, source, obstacles, {120, 30}).host.isEmpty());
        const auto shifted = pane::placeHint(output, {}, {}, {145, 0, 30, 44},
            {{130, 44, 60, 300}}, {120, 30}, {0, 0, 320, 44});
        QCOMPARE(shifted.rect, QRectF(10, 48, 120, 30));
    }
    void panel() {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import Pane.Input 1.0
            Window {
                visible: true; width: 200; height: 180
                property int clicks: 0
                Item {
                    width: 180; height: 120; clip: true
                    MouseArea {
                        id: button; objectName: "button"; width: 200; height: 200
                        hoverEnabled: true
                        onClicked: parent.Window.window.clicks++
                        ButtonHint {
                            source: button; active: button.containsMouse
                            text: "<plain> " + "hello ".repeat(12) + "end"
                        }
                    }
                }
                HintSlot {
                    objectName: "slot"; width: 200; anchors.bottom: parent.bottom
                    extraObstacles: [Qt.rect(0, 0, 200, 120)]
                }
            })", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* button = root->findChild<QQuickItem*>("button");
        QCOMPARE(pane::clippedRect(button), QRectF(0, 0, 180, 120));
        auto* slot = root->findChild<QQuickItem*>("slot");
        const auto bounds = pane::clippedRect(slot);
        const auto body = [&] { return slot->property("body").value<QQuickItem*>(); };
        QTest::mouseMove(window, {30, 30});
        QVERIFY(!body());
        QTRY_VERIFY(body());
        QCOMPARE(body()->parentItem(), slot);
        QCOMPARE(body()->property("host").toString(), "reserved");
        QCOMPARE(body()->property("source").value<QQuickItem*>(), button);
        QCOMPARE(pane::clippedRect(body()), bounds);
        QVERIFY(body()->property("pageCount").toInt() > 1);
        QString seen;
        for (int page = 0; page < body()->property("pageCount").toInt(); ++page) {
            QTRY_COMPARE(body()->property("page").toInt(), page);
            seen += body()->property("pageText").toString();
            QVERIFY(hasText(window, bounds));
        }
        QCOMPARE(seen, body()->property("text").toString());
        QTest::mouseClick(window, Qt::LeftButton, {}, {30, 30});
        QCOMPARE(root->property("clicks").toInt(), 1);
        QVERIFY(!body());
        QCOMPARE(pane::clippedRect(slot), bounds);
        QTest::mouseMove(window, {190, 150});
        QTest::mouseMove(window, {30, 30});
        QTest::mousePress(window, Qt::LeftButton, {}, {30, 30});
        QTest::qWait(500);
        QVERIFY(!body());
        QTest::mouseRelease(window, Qt::LeftButton, {}, {30, 30});
        QTest::mouseMove(window, {190, 150});
        QTest::mouseMove(window, {30, 30});
        QTRY_VERIFY(body());
        slot->setProperty("blocked", true);
        QVERIFY(!body());
        QTest::mouseMove(window, {190, 150});
        slot->setProperty("blocked", false);
        QTest::mouseMove(window, {30, 30});
        QTRY_VERIFY(body());
        button->parentItem()->setY(-10);
        QTRY_VERIFY(!body());
    }
    void inlineMenu() {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import QtQuick.Controls
            import Pane.Input 1.0
            Window {
                visible: true; width: 320; height: 240
                property bool requested: false
                property bool hovering: false
                Item {
                    id: source; width: 40; height: 40
                    ButtonHint { source: parent; text: "A"; active: source.Window.window.hovering }
                }
                Menu {
                    popupType: Popup.Item
                    x: 100; y: 80
                    visible: parent.Window.window.requested
                    MenuItem { text: "Open" }
                }
                HintSlot { objectName: "slot"; width: 320; anchors.bottom: parent.bottom }
            })", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* slot = root->findChild<QQuickItem*>("slot");
        const auto body = [&] { return slot->property("body").value<QQuickItem*>(); };
        root->setProperty("hovering", true);
        QTRY_VERIFY(body());
        root->setProperty("requested", true);
        QTRY_VERIFY(!body());
        root->setProperty("hovering", false);
        root->setProperty("hovering", true);
        QTest::qWait(500);
        QVERIFY(!body());
        root->setProperty("requested", false);
        root->setProperty("hovering", false);
        auto* device = QTest::createTouchDevice();
        QTest::touchEvent(window, device).press(0, {20, 20}, window);
        root->setProperty("hovering", true);
        QTest::qWait(500);
        QVERIFY(!body());
        QTest::touchEvent(window, device).release(0, {20, 20}, window);
        root->setProperty("hovering", false);
        QTest::mouseMove(window, {20, 20});
        root->setProperty("hovering", true);
        QTRY_VERIFY(body());
    }
    void centeredPanels_data() {
        QTest::addColumn<bool>("top");
        QTest::addColumn<bool>("tray");
        QTest::addColumn<QByteArray>("panel");
        QTest::addColumn<bool>("paginate");
        for (const auto& panel : {QByteArray("tasks"), QByteArray("sharing")})
            for (bool top : {true, false})
                for (bool tray : {true, false})
                    QTest::addRow("%s-%s-%s", panel.constData(), top ? "top" : "bottom", tray ? "tray" : "app")
                        << top << tray << panel << false;
        QTest::newRow("oversized-tray") << true << true << QByteArray("tasks") << true;
        QTest::newRow("oversized-app") << false << false << QByteArray("tasks") << true;
    }
    void centeredPanels() {
        QFETCH(bool, top);
        QFETCH(bool, tray);
        QFETCH(QByteArray, panel);
        QFETCH(bool, paginate);
        QQmlEngine engine;
        QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("HintPanels.qml")));
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* bar = qobject_cast<QQuickWindow*>(root.data());
        auto* obstacle = root->property(panel.constData()).value<QQuickWindow*>();
        auto* hint = root->property("hintWindow").value<QQuickWindow*>();
        QVERIFY(bar && obstacle && hint);
        bar->setProperty("positionTop", top);
        bar->setPosition(0, top ? 0 : 856);
        const QString title = QStringLiteral("Long title with punctuation and trailing words — ")
                                  .repeated(paginate ? 36 : 12);
        bar->setProperty("description", title);
        const auto expected = tray ? title : title + QStringLiteral(" · 1");
        const QPoint mouse(tray ? 402 : 26, 20);
        QVERIFY(QTest::qWaitForWindowExposed(bar));
        obstacle->show();
        QVERIFY(QTest::qWaitForWindowExposed(obstacle));
        QTest::mouseMove(bar, {250, 20});
        QTest::mouseMove(bar, mouse);
        QTRY_VERIFY(hint->isVisible());
        QVERIFY(QTest::qWaitForWindowExposed(hint));
        auto* body = hint->property("body").value<QQuickItem*>();
        QVERIFY(body);
        QCOMPARE(body->property("text").toString(), expected);
        QCOMPARE(hint->width(), 420);
        QCOMPARE(hint->y(), top ? 48 + obstacle->height() : 852 - obstacle->height() - hint->height());
        QVERIFY(QRect(0, 0, 420, 900).contains(hint->geometry()));
        QVERIFY(!hint->geometry().intersects(obstacle->geometry()));
        QVERIFY(!hint->geometry().intersects(bar->geometry()));
        const auto pages = body->property("pageCount").toInt();
        if (paginate) QVERIFY(pages > 1);
        const auto geometry = hint->geometry();
        QString shown;
        for (int page = 0; page < pages; ++page) {
            QTRY_COMPARE(body->property("page").toInt(), page);
            QCOMPARE(hint->geometry(), geometry);
            QVERIFY(hasText(hint, pane::clippedRect(body)));
            shown += body->property("pageText").toString();
        }
        QCOMPARE(shown, expected);
        QTest::mouseClick(bar, Qt::LeftButton, {}, mouse);
        QCOMPARE(bar->property("trayClicks").toInt(), tray ? 1 : 0);
        QCOMPARE(bar->property("appClicks").toInt(), tray ? 0 : 1);
        QVERIFY(!hint->isVisible());
    }
    void fullPanels_data() {
        QTest::addColumn<bool>("top");
        QTest::addColumn<QByteArray>("kind");
        for (bool top : {true, false})
            for (const auto& kind : {QByteArray("tasks"), QByteArray("calendar"), QByteArray("menu")})
                QTest::addRow("%s-%s", kind.constData(), top ? "top" : "bottom") << top << kind;
    }
    void fullPanels() {
        QFETCH(bool, top);
        QFETCH(QByteArray, kind);
        const bool menu = kind == "menu";
        const bool tasks = kind == "tasks";
        const int height = tasks ? 480 : 900;
        QQmlEngine engine;
        QQmlComponent component(&engine, QUrl::fromLocalFile(QFINDTESTDATA("HintPanels.qml")));
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* bar = qobject_cast<QQuickWindow*>(root.data());
        auto* panel = root->property(tasks ? "tasks" : "popup").value<QQuickWindow*>();
        auto* hint = root->property("hintWindow").value<QQuickWindow*>();
        QVERIFY(bar && panel && hint);
        bar->setProperty("modelData", QVariantMap{{"height", height}});
        bar->setProperty("positionTop", top);
        bar->setPosition(0, top ? 0 : height - 44);
        const QString title = QStringLiteral("Long tray title with punctuation — ").repeated(4) + "end";
        bar->setProperty("description", title);
        const QPoint mouse(402, 20);
        QVERIFY(QTest::qWaitForWindowExposed(bar));
        if (menu) QTest::mouseClick(bar, Qt::RightButton, {}, mouse);
        else panel->show();
        QVERIFY(QTest::qWaitForWindowExposed(panel));
        QCOMPARE(panel->geometry(), QRect(0, top ? 44 : 0, 420, height - 44));
        auto* slot = panel->findChild<QQuickItem*>(tasks ? "windowListHintSlot" : "calendarHintSlot");
        QVERIFY(slot);
        auto* controls = panel->findChild<QQuickItem*>(tasks ? "windowList" : menu ? "trayMenu" : "calendar");
        QVERIFY(controls && controls->isVisible());
        QTest::mouseMove(bar, {250, 20});
        const auto before = protectedRects(panel);
        const auto barBefore = protectedRects(bar);
        const auto month = controls->property("month");
        const auto reserved = pane::clippedRect(slot);
        const auto body = [&] { return slot->property("body").value<QQuickItem*>(); };
        QVERIFY(!before.isEmpty() && !barBefore.isEmpty());
        QVERIFY(!body());
        QTest::mouseMove(bar, mouse);
        if (menu) {
            QCOMPARE(bar->property("menuLoads").toInt(), 1);
            QVERIFY(!slot->isVisible());
            QTest::qWait(550);
            QVERIFY(!body());
        } else {
            QVERIFY(!reserved.isEmpty());
            QTRY_VERIFY(body());
            QCOMPARE(body()->window(), panel);
            QCOMPARE(body()->parentItem(), slot);
            auto* source = body()->property("source").value<QQuickItem*>();
            QVERIFY(source);
            QCOMPARE(source->objectName(), "trayButton");
            QCOMPARE(body()->property("host").toString(), "reserved");
            QCOMPARE(body()->property("text").toString(), title);
            const auto pages = body()->property("pageCount").toInt();
            QVERIFY(pages > 1);
            QString shown;
            for (int i = 0; i < pages; ++i) {
                QTRY_VERIFY(body() && body()->property("page").toInt() == i);
                QCOMPARE(pane::clippedRect(body()), reserved);
                const auto rect = reserved.translated(panel->position());
                QVERIFY(QRectF(0, 0, 420, height).contains(rect));
                QVERIFY(!rect.intersects(bar->geometry()));
                for (const auto& obstacle : before) QVERIFY(!reserved.intersects(obstacle));
                QCOMPARE(protectedRects(panel), before);
                QCOMPARE(protectedRects(bar), barBefore);
                QVERIFY(hasText(panel, reserved));
                shown += body()->property("pageText").toString();
            }
            QCOMPARE(shown, title);
        }
        QVERIFY(!hint->isVisible());
        QCOMPARE(protectedRects(panel), before);
        QCOMPARE(protectedRects(bar), barBefore);
        QTest::mouseClick(bar, Qt::LeftButton, {}, mouse);
        QCOMPARE(bar->property("trayClicks").toInt(), 1);
        QCOMPARE(bar->property("otherTrayCalls").toInt(), 0);
        QCOMPARE(bar->property("appClicks").toInt(), 0);
        QCOMPARE(bar->property("menuActions").toInt(), 0);
        QCOMPARE(bar->property("menuLoads").toInt(), menu ? 1 : 0);
        QVERIFY(!body() && !hint->isVisible());
        QVERIFY(panel->isVisible());
        QCOMPARE(controls->property("month"), month);
        QCOMPARE(pane::clippedRect(slot), reserved);
        QCOMPARE(protectedRects(panel), before);
        QCOMPARE(protectedRects(bar), barBefore);
    }
    void bar() {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        const auto file = QFINDTESTDATA("../../shell/ui/BarHintWindow.qml");
        QVERIFY(!file.isEmpty());
        component.setData(R"(
            import QtQuick
            import Pane.Input 1.0
            Window {
                id: bar
                width: 1000; height: 44; visible: true
                property bool positionTop: true
                property var modelData: ({})
                property QtObject barScreens: QtObject {
                    function configureHint(bar, win, output, rect, edge) {
                        win.x = rect.x; win.y = rect.y
                        win.width = rect.width; win.height = rect.height
                    }
                }
                readonly property BarHintWindow hintWindow: BarHintWindow { sourceBar: bar }
                MouseArea {
                    id: sourceItem
                    width: 44; height: 44; hoverEnabled: true
                    ButtonHint { source: sourceItem; active: sourceItem.containsMouse; text: "Terminal · 1" }
                }
            })", QUrl::fromLocalFile(QFileInfo(file).absolutePath() + "/TestBar.qml"));
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* presenter = root->property("hintWindow").value<QQuickWindow*>();
        QVERIFY(presenter);
        for (bool top : {true, false}) {
            root->setProperty("positionTop", top);
            QTest::mouseMove(window, {90, 30});
            QTest::mouseMove(window, {15, 20});
            QTRY_VERIFY(presenter->isVisible());
            QVERIFY(QTest::qWaitForWindowExposed(presenter));
            QVERIFY(presenter->flags().testFlag(Qt::WindowTransparentForInput));
            QVERIFY(presenter->flags().testFlag(Qt::WindowDoesNotAcceptFocus));
            QCOMPARE(presenter->x(), 0);
            QCOMPARE(presenter->y(), top ? 48 : 652 - presenter->height());
            auto* body = presenter->property("body").value<QQuickItem*>();
            QVERIFY(body);
            QCOMPARE(body->property("pageText").toString(), QStringLiteral("Terminal · 1"));
            QVERIFY(hasText(presenter, pane::clippedRect(body)));
            QTest::mouseClick(window, Qt::LeftButton, {}, {15, 20});
            QVERIFY(!presenter->isVisible());
        }
        QQmlComponent panel(&engine);
        panel.setData(R"(
            import QtQuick
            import Pane.Input 1.0
            PanelWindow {
                width: 1000; height: 656; visible: true
                HintSlot { width: 960; anchors.bottom: parent.bottom; objectName: "panelSlot" }
            })", QUrl::fromLocalFile(QFileInfo(file).absolutePath() + "/TestOverlay.qml"));
        QScopedPointer<QObject> overlay(panel.create());
        QVERIFY2(overlay, qPrintable(panel.errorString()));
        auto* panelWindow = qobject_cast<QQuickWindow*>(overlay.data());
        QVERIFY(QTest::qWaitForWindowExposed(panelWindow));
        auto* slot = overlay->findChild<QQuickItem*>("panelSlot");
        QTest::mouseMove(window, {90, 30});
        QTest::mouseMove(window, {15, 20});
        QTRY_VERIFY(slot->property("body").value<QQuickItem*>());
        auto* body = slot->property("body").value<QQuickItem*>();
        QCOMPARE(body->parentItem(), slot);
        QCOMPARE(body->property("host").toString(), "reserved");
        QVERIFY(hasText(panelWindow, pane::clippedRect(body)));
        QVERIFY(!presenter->isVisible());
        panelWindow->hide();
        QTRY_VERIFY(!slot->property("body").value<QQuickItem*>());
    }
private:
    static QList<QRectF> protectedRects(QQuickWindow* window) {
        QList<QRectF> rects;
        const auto visit = [&](auto&& self, QQuickItem* item) -> void {
            if (!item->isVisible()) return;
            if (item->inherits("QQuickAbstractButton") || item->inherits("QQuickScrollBar")
                || item->objectName() == "calendar" || item->objectName() == "windowList") {
                const auto rect = pane::clippedRect(item);
                if (!rect.isEmpty()) rects.append(rect);
            }
            for (auto* child : item->childItems()) self(self, child);
        };
        visit(visit, window->contentItem());
        return rects;
    }
    static bool hasText(QQuickWindow* window, QRectF rect) {
        const auto image = window->grabWindow();
        if (image.isNull()) return false;
        const auto sx = qreal(image.width()) / window->width();
        const auto sy = qreal(image.height()) / window->height();
        const auto inner = rect.adjusted(4, 3, -4, -3);
        int background = 0, ink = 0;
        for (int y = qCeil(inner.top() * sy); y < inner.bottom() * sy; ++y) {
            for (int x = qCeil(inner.left() * sx); x < inner.right() * sx; ++x) {
                const auto color = image.pixelColor(x, y);
                if (color.alpha() > 0 && color.red() < 60) ++background;
                if (color.alpha() > 0 && color.red() > 150) ++ink;
            }
        }
        return background > 10 && ink > 3;
    }
};

QTEST_MAIN(HintTest)
#include "HintTest.moc"
