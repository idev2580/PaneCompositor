// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/osk/OskController.hpp"

#include <LayerShellQt/Window>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QGuiApplication>
#include <QWindow>

namespace pane::osk {
namespace {

constexpr const char* inputsService = "org.pane.Compositor.Inputs";
constexpr const char* inputsPath = "/org/pane/Compositor/Inputs";
constexpr const char* inputsInterface = "org.pane.Compositor.Inputs";

constexpr const char* settingsService = "org.pane.Settings";
constexpr const char* shellPath = "/org/pane/Settings/Shell";
constexpr const char* shellInterface = "org.pane.Settings.Shell";

} // namespace

OskController::OskController(QObject* parent) : QObject{parent} {
    inputsIface_ = new QDBusInterface{QString::fromLatin1(inputsService),
        QString::fromLatin1(inputsPath), QString::fromLatin1(inputsInterface),
        QDBusConnection::sessionBus(), this};
    shellIface_ = new QDBusInterface{QString::fromLatin1(settingsService),
        QString::fromLatin1(shellPath), QString::fromLatin1(shellInterface),
        QDBusConnection::sessionBus(), this};

    QDBusConnection::sessionBus().connect(QString::fromLatin1(inputsService),
        QString::fromLatin1(inputsPath), QString::fromLatin1(inputsInterface),
        QStringLiteral("OskVisibleChanged"), this,
        SLOT(onOskVisibleChanged(bool)));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(settingsService),
        QString::fromLatin1(shellPath), QString::fromLatin1(shellInterface),
        QStringLiteral("ColorSchemeChanged"), this, SLOT(onThemeSignal()));
    QDBusConnection::sessionBus().connect(QString::fromLatin1(settingsService),
        QString::fromLatin1(shellPath), QString::fromLatin1(shellInterface),
        QStringLiteral("MainColorChanged"), this, SLOT(onThemeSignal()));
    connect(QDBusConnection::sessionBus().interface(),
        &QDBusConnectionInterface::serviceOwnerChanged, this,
        &OskController::onServiceOwnerChanged);

    queryCompositor();
    queryTheme();
}

void OskController::attachWindow(QWindow* window, int keyboardHeight) {
    window_ = window;
    keyboardHeight_ = std::max(120, keyboardHeight);
    if (!window_) {
        return;
    }
    if (QGuiApplication::platformName() == QStringLiteral("wayland")) {
        using Layer = LayerShellQt::Window;
        auto* layer = Layer::get(window_);
        layer->setScope(QStringLiteral("pane-osk"));
        layer->setLayer(Layer::LayerOverlay);
        layer->setAnchors(Layer::Anchors{Layer::AnchorBottom} |
            Layer::AnchorLeft | Layer::AnchorRight);
        layer->setDesiredSize(QSize{0, keyboardHeight_});
        layer->setExclusiveZone(keyboardHeight_);
        layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
        layer->setCloseOnDismissed(false);
    }
    applyVisibility();
}

void OskController::onOskVisibleChanged(bool visible) {
    if (visible_ == visible) {
        return;
    }
    visible_ = visible;
    Q_EMIT visibleChanged();
    applyVisibility();
}

void OskController::onThemeSignal() {
    queryTheme();
}

void OskController::onServiceOwnerChanged(const QString& name, const QString&,
    const QString&) {
    if (name == QString::fromLatin1(inputsService)) {
        queryCompositor();
    } else if (name == QString::fromLatin1(settingsService)) {
        queryTheme();
    }
}

void OskController::queryCompositor() {
    const QDBusReply<bool> reply =
        inputsIface_->call(QStringLiteral("GetOskVisible"));
    if (reply.isValid()) {
        onOskVisibleChanged(reply.value());
    }
}

void OskController::queryTheme() {
    bool changed = false;
    const QDBusReply<QString> scheme =
        shellIface_->call(QStringLiteral("GetColorScheme"));
    if (scheme.isValid() &&
        (scheme.value() == QStringLiteral("dark") ||
            scheme.value() == QStringLiteral("light")) &&
        colorScheme_ != scheme.value()) {
        colorScheme_ = scheme.value();
        changed = true;
    }
    const QDBusReply<QString> color =
        shellIface_->call(QStringLiteral("GetMainColor"));
    if (color.isValid() &&
        (color.value() == QStringLiteral("purple") ||
            color.value() == QStringLiteral("blue")) &&
        mainColor_ != color.value()) {
        mainColor_ = color.value();
        changed = true;
    }
    if (changed) {
        Q_EMIT themeChanged();
    }
}

void OskController::applyVisibility() {
    if (!window_) {
        return;
    }
    if (QGuiApplication::platformName() == QStringLiteral("wayland")) {
        auto* layer = LayerShellQt::Window::get(window_);
        layer->setExclusiveZone(visible_ ? keyboardHeight_ : 0);
    }
    window_->setVisible(visible_);
}

} // namespace pane::osk
