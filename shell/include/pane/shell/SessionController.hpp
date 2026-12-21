// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
namespace pane::shell {
class SessionController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString userName READ userName CONSTANT)
    Q_PROPERTY(QString userIcon READ userIcon CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
    explicit SessionController(QObject* parent = nullptr) : QObject{parent} {}
    QString userName() const;
    QString userIcon() const;
    QString error() const { return error_; }
    bool busy() const { return busy_; }
    Q_INVOKABLE void request(const QString& action);
Q_SIGNALS:
    void changed();
private:
    void finish(const QString& error);
    QString error_;
    bool busy_{};
};
}
