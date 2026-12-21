// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>

class QDBusInterface;
class QWindow;

namespace pane::osk {

// Synchronizes OSK window visibility with org.pane.Compositor.Inputs and
// theme colours with org.pane.Settings.Shell, and configures LayerShellQt
// bottom-edge exclusive-zone placement on the OSK window.
class OskController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool visible READ visible NOTIFY visibleChanged)
    Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY themeChanged)
    Q_PROPERTY(QString mainColor READ mainColor NOTIFY themeChanged)

public:
    explicit OskController(QObject* parent = nullptr);

    [[nodiscard]] bool visible() const noexcept { return visible_; }
    [[nodiscard]] QString colorScheme() const { return colorScheme_; }
    [[nodiscard]] QString mainColor() const { return mainColor_; }

    void attachWindow(QWindow* window, int keyboardHeight);

Q_SIGNALS:
    void visibleChanged();
    void themeChanged();

private Q_SLOTS:
    void onOskVisibleChanged(bool visible);
    void onThemeSignal();
    void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
        const QString& newOwner);

private:
    void queryCompositor();
    void queryTheme();
    void applyVisibility();

    QDBusInterface* inputsIface_{nullptr};
    QDBusInterface* shellIface_{nullptr};
    QWindow* window_{nullptr};
    int keyboardHeight_{280};
    bool visible_{false};
    QString colorScheme_{QStringLiteral("dark")};
    QString mainColor_{QStringLiteral("purple")};
};

} // namespace pane::osk
