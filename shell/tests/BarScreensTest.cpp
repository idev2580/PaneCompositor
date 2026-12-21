// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/BarScreens.hpp"
#include "pane/shell/CompositorWindows.hpp"
#include "pane/shell/DesktopScreens.hpp"
#include "pane/shell/ShellSettings.hpp"

#include <QGuiApplication>
#include <QtTest>

using pane::shell::BarScreens;
using pane::shell::CompositorWindows;
using pane::shell::DesktopScreens;
using pane::shell::ShellSettings;

class BarScreensTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void effectivePortrait_data();
    void effectivePortrait();
    void effectiveLogicalWidth();
    void primaryIndex();
    void shellEmptyWithoutDaemon();
    void noTargetsWithoutDaemon();
    void desktopScreensTrackConnectedScreens();
    void centerWindowWithoutCompositor();
};

void BarScreensTest::effectivePortrait_data() {
    QTest::addColumn<int>("width");
    QTest::addColumn<int>("height");
    QTest::addColumn<unsigned>("transform");
    QTest::addColumn<bool>("portrait");
    QTest::addRow("landscape") << 1920 << 1080 << 0u << false;
    QTest::addRow("portrait") << 1080 << 1920 << 0u << true;
    QTest::addRow("rotated90") << 1920 << 1080 << 1u << true;
    QTest::addRow("rotated180") << 1920 << 1080 << 2u << false;
    QTest::addRow("rotated270") << 1920 << 1080 << 3u << true;
    QTest::addRow("flipped") << 1920 << 1080 << 4u << false;
    QTest::addRow("flipped90") << 1920 << 1080 << 5u << true;
    QTest::addRow("flipped180") << 1920 << 1080 << 6u << false;
    QTest::addRow("flipped270") << 1920 << 1080 << 7u << true;
    QTest::addRow("square") << 100 << 100 << 0u << false;
    QTest::addRow("squareRotated") << 100 << 100 << 1u << false;
}

void BarScreensTest::effectivePortrait() {
    QFETCH(int, width);
    QFETCH(int, height);
    QFETCH(unsigned, transform);
    QFETCH(bool, portrait);
    QCOMPARE(BarScreens::effectivePortrait(width, height, transform), portrait);
}

void BarScreensTest::effectiveLogicalWidth() {
    QCOMPARE(BarScreens::effectiveLogicalWidth(1920, 1080, 0u, 1.0), 1920);
    QCOMPARE(BarScreens::effectiveLogicalWidth(3840, 2160, 0u, 2.0), 1920);
    QCOMPARE(BarScreens::effectiveLogicalWidth(2880, 1800, 0u, 1.5), 1920);
    QCOMPARE(BarScreens::effectiveLogicalWidth(2880, 1800, 1u, 1.5), 1200);
    QCOMPARE(BarScreens::effectiveLogicalWidth(2560, 1600, 0u, 1.25), 2048);
    // Invalid scale falls back safely to 1.0.
    QCOMPARE(BarScreens::effectiveLogicalWidth(1920, 1080, 0u, 0.0), 1920);
}

void BarScreensTest::primaryIndex() {
    QCOMPARE(BarScreens::primaryIndex({}, "HDMI-A-1", 0), -1);
    const QStringList names{QStringLiteral("HDMI-A-1"), QStringLiteral("eDP-1")};
    // Compositor primary by connector name wins over Qt primary.
    QCOMPARE(BarScreens::primaryIndex(names, QStringLiteral("eDP-1"), 0), 1);
    // Unknown compositor name falls back to Qt primary.
    QCOMPARE(BarScreens::primaryIndex(names, QStringLiteral("DP-9"), 1), 1);
    QCOMPARE(BarScreens::primaryIndex(names, QString(), 1), 1);
    // Invalid Qt primary falls back to the first screen.
    QCOMPARE(BarScreens::primaryIndex(names, QString(), -1), 0);
    QCOMPARE(BarScreens::primaryIndex(names, QString(), 7), 0);
}

void BarScreensTest::shellEmptyWithoutDaemon() {
    ShellSettings settings;
    QVERIFY(!settings.available());
    QVERIFY(settings.barPosition().isEmpty());
    QVERIFY(settings.barMonitors().isEmpty());
    settings.refresh();
    QVERIFY(!settings.available());
    QVERIFY(settings.barPosition().isEmpty());
    QVERIFY(settings.barMonitors().isEmpty());
}

void BarScreensTest::noTargetsWithoutDaemon() {
    ShellSettings settings;
    BarScreens screens{&settings};
    QVERIFY(screens.targets().isEmpty());
    screens.refresh();
    QVERIFY(screens.targets().isEmpty());
}

void BarScreensTest::desktopScreensTrackConnectedScreens() {
    DesktopScreens screens;
    QCOMPARE(screens.targets().size(), QGuiApplication::screens().size());
    screens.refresh();
    QCOMPARE(screens.targets().size(), QGuiApplication::screens().size());
}

void BarScreensTest::centerWindowWithoutCompositor() {
    CompositorWindows windows;
    QVERIFY(!windows.centerWindow(QStringLiteral("app"), QStringLiteral("title")));
}

int main(int argc, char** argv) {
    QGuiApplication app{argc, argv};
    BarScreensTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "BarScreensTest.moc"
