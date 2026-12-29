// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTouchEvent>
#include <QtQuickTest/quicktest.h>

class SettingsSetup : public QObject {
    Q_OBJECT
    const QPointingDevice *device = nullptr;
    bool eventFilter(QObject *, QEvent *event) override {
        if (event->type() == QEvent::TouchBegin)
            device = static_cast<QTouchEvent *>(event)->pointingDevice();
        return false;
    }
public slots:
    void watchTouch(QQuickWindow *window) {
        device = nullptr;
        window->installEventFilter(this);
    }
    bool cancelTouch(QQuickWindow *window) {
        window->removeEventFilter(this);
        if (!device) return false;
        QTouchEvent cancel(QEvent::TouchCancel, device);
        QCoreApplication::sendEvent(window, &cancel);
        return true;
    }
    void qmlEngineAvailable(QQmlEngine *engine) {
        QFile file(QUICK_TEST_SOURCE_DIR "/../../common/tests/hover_expectations.json");
        if (!file.open(QIODevice::ReadOnly))
            qFatal("Cannot load hover expectations: %s", qPrintable(file.errorString()));
        const auto data = QJsonDocument::fromJson(file.readAll());
        if (!data.isObject())
            qFatal("Invalid hover expectations");
        auto *context = engine->rootContext();
        context->setContextProperty("hoverExpectations", data.toVariant());
        context->setContextProperty("holdInterval", QGuiApplication::styleHints()->mousePressAndHoldInterval());
        context->setContextProperty("settingsFrames", this);
    }

    // Examine the composited frame, not the isolated item (which might be
    // behind a page). Exclude the outline and require contrasting glyphs.
    bool hasText(QQuickItem *body) const {
        auto *window = body->window();
        const QImage image = window->grabWindow();
        const qreal dpr = image.devicePixelRatio();
        const QRectF rect = body->mapRectToScene(body->boundingRect()).adjusted(5, 3, -5, -3);
        const QRect pixels = QRectF(rect.topLeft() * dpr, rect.size() * dpr).toRect();
        if (!image.rect().contains(pixels) || pixels.isEmpty()) return false;
        const auto background = qGray(image.pixel(pixels.topLeft()));
        int contrast = 0;
        for (int y = pixels.top(); y <= pixels.bottom(); ++y)
            for (int x = pixels.left(); x <= pixels.right(); ++x)
                if (qAbs(qGray(image.pixel(x, y)) - background) > 80 && ++contrast >= 10)
                    return true;
        return false;
    }
};
QUICK_TEST_MAIN_WITH_SETUP(pane_settings_navigation, SettingsSetup)
#include "main.moc"
