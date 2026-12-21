// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QVariantList>
#include <memory>
namespace pane::shell {
class CompositorWindows;
class WindowConnection;
class WindowModel final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList windows READ windows NOTIFY changed)
    Q_PROPERTY(QVariantList groups READ groups NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
public:
    explicit WindowModel(QObject* parent = nullptr);
    ~WindowModel() override;
    QVariantList windows() const;
    QVariantList groups() const;
    bool available() const;
    Q_INVOKABLE void activate(int id);
    Q_INVOKABLE void close(int id);
    Q_INVOKABLE void setMaximized(int id, bool maximized);
    Q_INVOKABLE void setMinimized(int id, bool minimized);
    Q_INVOKABLE bool centerWindow(int id);
    Q_INVOKABLE bool isRunning(const QString& appId) const;
Q_SIGNALS:
    void changed();
private:
    std::unique_ptr<WindowConnection> connection_;
    std::unique_ptr<CompositorWindows> compositor_;
};
}
