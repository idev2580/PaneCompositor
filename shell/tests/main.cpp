// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include <QtQuickTest/quicktest.h>
#include "pane/shell/TrayWatcher.hpp"
#include <QFile>
#include <QJsonDocument>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QQmlContext>
#include <QQmlEngine>

class Setup : public QObject {
    Q_OBJECT
    QPointingDevice screenDevice{"Test touchscreen", 42, QInputDevice::DeviceType::TouchScreen,
                                 QPointingDevice::PointerType::Finger, QInputDevice::Capability::Position, 1, 0};
public slots:
    void sendTouchscreenClick(QQuickItem* target) {
        auto* window = target->window();
        const auto center = target->boundingRect().center();
        const auto scene = target->mapToScene(center);
        const auto global = target->mapToGlobal(center);
        for (auto type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease}) {
            const auto buttons = type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton;
            QMouseEvent event(type, scene, scene, global, Qt::LeftButton, buttons, Qt::NoModifier, &screenDevice);
            QCoreApplication::sendEvent(window, &event);
        }
    }

    void qmlEngineAvailable(QQmlEngine* engine) {
        auto* context = engine->rootContext();
        QFile file(QStringLiteral(QUICK_TEST_SOURCE_DIR "/../../common/tests/hover_expectations.json"));
        if (!file.open(QIODevice::ReadOnly))
            qFatal("Cannot read hover expectations: %s", qPrintable(file.errorString()));
        const auto expectations = QJsonDocument::fromJson(file.readAll());
        if (!expectations.isObject()) qFatal("Invalid hover expectations");
        context->setContextProperty("hoverExpectations", expectations.toVariant());
        context->setContextProperty("testInput", this);
        context->setContextProperty("captureDirectory", qEnvironmentVariable("PANE_TEST_CAPTURE"));
        if (qEnvironmentVariableIsSet("PANE_TEST_TRAY")) {
            auto* tray = new pane::shell::TrayWatcher;
            tray->setParent(engine);
            context->setContextProperty("testTray", tray);
        }
    }
};
QUICK_TEST_MAIN_WITH_SETUP(pane_shell, Setup)
#include "main.moc"
