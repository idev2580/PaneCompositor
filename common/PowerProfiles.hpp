// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QStringList>

namespace pane {
class PowerProfiles final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList labels READ labels NOTIFY changed)
    Q_PROPERTY(int current READ current NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
    PowerProfiles();
    QStringList labels() const { return labels_; }
    int current() const { return current_; }
    bool busy() const { return busy_; }
    Q_INVOKABLE void select(int index);
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void refresh();
private:
    QStringList ids_;
    QStringList labels_;
    int current_{-1};
    bool busy_{false};
};
}
