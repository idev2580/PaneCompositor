// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QLineF>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickWindow>
#include <QTouchEvent>

namespace pane {

// Quick may split one multi-point update into separate single-point begins
// for siblings. Inspect the original event before either item receives it.
class ClickAreaWindow final : public QObject {
    Q_OBJECT
public:
    static ClickAreaWindow* get(QQuickWindow* window) {
        if (!window) return nullptr;
        auto* existing = window->findChild<ClickAreaWindow*>(Qt::FindDirectChildrenOnly);
        return existing ? existing : new ClickAreaWindow(window);
    }
    bool multiple = false;

    void accepted(const QTouchEvent& touch) {
        for (const auto& point : touch.points()) {
            if (point.state() == QEventPoint::Pressed)
                echoes_.append({touch.pointingDevice(), point.id(), point.globalPosition()});
        }
    }

private:
    // A canceled click still owns its synthetic mouse echo. Keep contacts
    // separate until the echo or the next sequence on that same device.
    struct Echo {
        QPointer<const QPointingDevice> device;
        int id;
        QPointF position;
    };
    QList<Echo> echoes_;
    QList<QPointer<const QPointingDevice>> devices_;
    explicit ClickAreaWindow(QQuickWindow* window) : QObject(window) {
        window->installEventFilter(this);
    }
    bool eventFilter(QObject*, QEvent* event) override {
        switch (event->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::TouchCancel: {
            auto* touch = static_cast<QTouchEvent*>(event);
            const auto* device = touch->pointingDevice();
            if (event->type() == QEvent::TouchBegin) {
                devices_.removeAll(nullptr);
                if (!devices_.contains(device)) devices_.append(device);
                echoes_.removeIf([device](const Echo& echo) {
                    return !echo.device || echo.device == device;
                });
            }
            multiple = touch->pointCount() > 1 || devices_.size() > 1;
            if (event->type() == QEvent::TouchEnd || event->type() == QEvent::TouchCancel)
                devices_.removeAll(device);
            for (auto& echo : echoes_) {
                if (echo.device != device) continue;
                if (const auto* point = touch->pointById(echo.id))
                    echo.position = point->globalPosition();
            }
            break;
        }
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseButtonRelease: {
            const auto* mouse = static_cast<QMouseEvent*>(event);
            // Touch-only overlays let mouse events reach the native control.
            // Exclude just the mouse echo of a touch we handled ourselves.
            for (auto it = echoes_.begin(); it != echoes_.end(); ++it) {
                if (it->device != mouse->pointingDevice()
                    || QLineF(it->position, mouse->globalPosition()).length() >= 2) continue;
                if (event->type() == QEvent::MouseButtonRelease) echoes_.erase(it);
                return true;
            }
            break;
        }
        default: break;
        }
        return false;
    }
};

} // namespace pane
