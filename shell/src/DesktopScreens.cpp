// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/DesktopScreens.hpp"
#include "pane/shell/LayerSurface.hpp"

#include <QDBusConnection>
#include <QGuiApplication>
#include <QScreen>
#include <QWindow>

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
        if (first.value(QStringLiteral("screen")).value<QScreen*>() !=
            second.value(QStringLiteral("screen")).value<QScreen*>()) {
            return false;
        }
        if (first.value(QStringLiteral("name")) != second.value(QStringLiteral("name"))) {
            return false;
        }
    }
    return true;
}

} // namespace

DesktopScreens::DesktopScreens(QObject* parent) : QObject{parent} {
    QDBusConnection::sessionBus().connect(QString::fromLatin1(displayService),
        QString::fromLatin1(displayPath), QString::fromLatin1(displayInterface),
        QStringLiteral("OutputsChanged"), this, SLOT(onCompositorChanged()));
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &DesktopScreens::refresh);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &DesktopScreens::refresh);
    refresh();
}

void DesktopScreens::configureBackground(QObject* background, QObject* screen) {
    auto* window = qobject_cast<QWindow*>(background);
    if (!window) return;
    if (QGuiApplication::platformName() != QStringLiteral("wayland")) return;
    auto* target = qobject_cast<QScreen*>(screen);
    LayerSurface::configure(*window, LayerSurface::Role::Background, 0,
        LayerSurface::Position::Top, target);
    window->show();
}

void DesktopScreens::refresh() {
    QVariantList next;
    for (QScreen* screen : QGuiApplication::screens()) {
        next.push_back(QVariantMap{
            {QStringLiteral("screen"), QVariant::fromValue(screen)},
            {QStringLiteral("name"), screen->name()},
        });
    }
    if (!sameTargets(targets_, next)) {
        targets_ = next;
        Q_EMIT targetsChanged();
    }
}

void DesktopScreens::onCompositorChanged() {
    refresh();
}

} // namespace pane::shell
