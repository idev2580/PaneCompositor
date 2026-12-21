// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/RotationControl.hpp"
#include <QDBusArgument>
#include <QVariantMap>
namespace pane::shell {
RotationControl::RotationControl(QObject* parent) : SettingsClient{QStringLiteral("Display"), parent} {
    watch("OutputsChanged");
    watch("OutputChanged");
    reload();
}
void RotationControl::reload() {
    QString internal;
    bool autoRotate = false;
    const QStringList outputs = call("GetOutputs").toStringList();
    for (const QString& name : outputs) {
        const QVariantMap info = qdbus_cast<QVariantMap>(call("GetOutput", {name}));
        if (info.value(QStringLiteral("internal")).toBool()) {
            internal = name;
            autoRotate = info.value(QStringLiteral("auto_rotate")).toBool();
            break;
        }
    }
    output_ = internal;
    autoRotate_ = autoRotate;
    Q_EMIT stateChanged();
}
void RotationControl::setAutoRotate(bool enabled) {
    if (output_.isEmpty()) return;
    call("ApplyOutput", {output_, QVariantMap{{QStringLiteral("auto_rotate"), enabled}}});
}
}
