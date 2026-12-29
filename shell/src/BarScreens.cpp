// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/BarScreens.hpp"
#include "pane/shell/LayerSurface.hpp"
#include "pane/shell/ShellSettings.hpp"
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QGuiApplication>
#include <QScreen>
#include <QWindow>
#include <algorithm>
#include <cmath>
namespace pane::shell {
namespace {
constexpr const char* displayService = "org.pane.Compositor";
constexpr const char* displayPath = "/org/pane/Compositor/Display";
constexpr const char* displayInterface = "org.pane.Compositor.Display";
bool sameTargets(const QVariantList& a, const QVariantList& b) {
    if (a.size() != b.size()) return false;
    for (qsizetype i = 0; i < a.size(); ++i) {
        const auto first = a[i].toMap();
        const auto second = b[i].toMap();
        if (first.value("screen").value<QScreen*>() != second.value("screen").value<QScreen*>()) return false;
        if (first.value("name") != second.value("name")) return false;
        if (first.value("portrait") != second.value("portrait")) return false;
        if (first.value("width") != second.value("width")) return false;
        if (first.value("height") != second.value("height")) return false;
    }
    return true;
}
}
BarScreens::BarScreens(ShellSettings* settings, QObject* parent)
    : QObject{parent}, settings_{settings} {
    display_ = new QDBusInterface{QString::fromLatin1(displayService),
        QString::fromLatin1(displayPath), QString::fromLatin1(displayInterface),
        QDBusConnection::sessionBus(), this};
    QDBusConnection::sessionBus().connect(QString::fromLatin1(displayService),
        QString::fromLatin1(displayPath), QString::fromLatin1(displayInterface),
        QStringLiteral("OutputsChanged"), this, SLOT(onCompositorChanged()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(displayService),
        QString::fromLatin1(displayPath), QString::fromLatin1(displayInterface),
        QStringLiteral("OutputChanged"), this, SLOT(onCompositorOutputChanged(QString)));
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &BarScreens::refresh);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &BarScreens::refresh);
    connect(qGuiApp, &QGuiApplication::primaryScreenChanged, this, &BarScreens::refresh);
    connect(settings_, &ShellSettings::barMonitorsChanged, this, &BarScreens::refresh);
    refresh();
}
bool BarScreens::effectivePortrait(int width, int height, unsigned transform) {
    // WL_OUTPUT_TRANSFORM_* odd values (90/270, plain or flipped) swap axes.
    const bool swapped = (transform % 2) == 1;
    const int effectiveWidth = swapped ? height : width;
    const int effectiveHeight = swapped ? width : height;
    return effectiveHeight > effectiveWidth;
}
int BarScreens::effectiveLogicalWidth(int width, int height, unsigned transform, double scale) {
    const bool swapped = (transform % 2) == 1;
    const int physicalWidth = swapped ? height : width;
    const double safeScale = scale > 0.0 ? scale : 1.0;
    return std::max(1, static_cast<int>(std::lround(physicalWidth / safeScale)));
}
int BarScreens::primaryIndex(const QStringList& screenNames, const QString& compositorPrimary, int qtPrimary) {
    if (screenNames.isEmpty()) return -1;
    if (!compositorPrimary.isEmpty()) {
        const auto byName = screenNames.indexOf(compositorPrimary);
        if (byName >= 0) return static_cast<int>(byName);
    }
    if (qtPrimary >= 0 && qtPrimary < screenNames.size()) return qtPrimary;
    return 0;
}
void BarScreens::configureBar(QObject* bar, QObject* screen) {
    auto* window = qobject_cast<QWindow*>(bar);
    if (!window) return;
    if (QGuiApplication::platformName() != QStringLiteral("wayland")) return;
    auto* target = qobject_cast<QScreen*>(screen);
    const int height = std::max(1, window->property("height").toInt());
    LayerSurface::configure(*window, LayerSurface::Role::TopBar, height,
        LayerSurface::positionFromString(settings_->barPosition()), target);
    updateInput(bar);
    window->show();
}
bool BarScreens::configureHint(QObject* bar, QObject* hint, QRect output, QRect rect, const QString& edge) {
    auto* source = qobject_cast<QWindow*>(bar);
    auto* window = qobject_cast<QWindow*>(hint);
    if (!source || !source->screen() || !window || window->isVisible() ||
        !source->isVisible() || !rect.isValid() || !output.contains(rect)) return false;
    window->setFlags(Qt::Window | Qt::FramelessWindowHint |
        Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
    window->setScreen(source->screen());
    if (QGuiApplication::platformName() != QStringLiteral("wayland")) {
        window->setGeometry(rect);
        return true;
    }
    const auto position = LayerSurface::positionFromString(edge);
    const int margin = position == LayerSurface::Position::Top
        ? rect.top() - output.top() : output.bottom() - rect.bottom();
    if (margin < source->height() + 4) return false;
    window->resize(rect.size());
    LayerSurface::configure(*window, LayerSurface::Role::ButtonHint, source->height(),
        position, source->screen(), QPoint(rect.left() - output.left(), margin));
    return true;
}
void BarScreens::updateInput(QObject* bar) {
    auto* window = qobject_cast<QWindow*>(bar);
    if (!window) return;
    // Keep layer geometry stable. Only the reveal strip receives input.
    window->setMask(bar->property("concealed").toBool()
        ? QRegion(0, 0, window->width(), 5) : QRegion{});
}
void BarScreens::repositionBar(QObject* bar) {
    auto* window = qobject_cast<QWindow*>(bar);
    if (!window) return;
    if (QGuiApplication::platformName() != QStringLiteral("wayland")) return;
    const int height = std::max(1, window->property("height").toInt());
    LayerSurface::reposition(*window, LayerSurface::Role::TopBar, height,
        LayerSurface::positionFromString(settings_->barPosition()));
}
void BarScreens::refresh() {
    const QList<QScreen*> screens = QGuiApplication::screens();
    for (QScreen* screen : screens)
        connect(screen, &QScreen::geometryChanged, this, &BarScreens::refresh, Qt::UniqueConnection);
    const QString mode = settings_->barMonitors();
    if (mode != QStringLiteral("all") && mode != QStringLiteral("primary")) {
        if (!targets_.isEmpty()) {
            qWarning("Shell bar mode unknown; hiding bars until the settings daemon provides it");
            targets_.clear();
            Q_EMIT targetsChanged();
        }
        return;
    }
    const bool all = mode == QStringLiteral("all");
    QStringList names;
    for (QScreen* screen : screens) names.push_back(screen->name());
    const QString primaryName = all ? QString{} : compositorPrimary();
    const int qtPrimary = static_cast<int>(screens.indexOf(QGuiApplication::primaryScreen()));
    const int target = primaryIndex(names, primaryName, qtPrimary);
    QVariantList next;
    for (qsizetype i = 0; i < screens.size(); ++i) {
        if (!all && i != target) continue;
        QScreen* screen = screens[i];
        const OutputInfo info = outputInfo(screen->name());
        bool portrait = screen->geometry().height() > screen->geometry().width();
        int width = screen->geometry().width();
        int height = screen->geometry().height();
        if (info.known && info.width > 0 && info.height > 0) {
            portrait = effectivePortrait(info.width, info.height, info.transform);
            width = effectiveLogicalWidth(info.width, info.height, info.transform, info.scale);
            height = effectiveLogicalWidth(info.height, info.width, info.transform, info.scale);
        }
        next.push_back(QVariantMap{{"screen", QVariant::fromValue(screen)},
            {"name", screen->name()}, {"portrait", portrait}, {"width", width}, {"height", height}});
    }
    if (!sameTargets(targets_, next)) {
        targets_ = next;
        Q_EMIT targetsChanged();
    }
}
void BarScreens::onCompositorChanged() {
    refresh();
}
void BarScreens::onCompositorOutputChanged(const QString&) {
    refresh();
}
BarScreens::OutputInfo BarScreens::outputInfo(const QString& name) {
    const QDBusReply<QVariantMap> reply = display_->call(QStringLiteral("GetOutput"), name);
    if (!reply.isValid()) return {};
    const QVariantMap info = reply.value();
    const double scale = info.value("scale", 1.0).toDouble();
    return {info.value("width").toInt(), info.value("height").toInt(),
        info.value("transform").toUInt(), scale > 0.0 ? scale : 1.0, true};
}
QString BarScreens::compositorPrimary() {
    const QDBusReply<QString> reply = display_->call(QStringLiteral("GetPrimary"));
    return reply.isValid() ? reply.value() : QString{};
}
}
