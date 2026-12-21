// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QVariantList>

namespace pane::shell {

// Tracks every connected Qt screen so the shell keeps one LayerBackground
// wallpaper window per output. Bridges each DesktopBackground window to
// its LayerShellQt configuration before showing it.
class DesktopScreens final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList targets READ targets NOTIFY targetsChanged)

public:
    explicit DesktopScreens(QObject* parent = nullptr);

    QVariantList targets() const { return targets_; }
    Q_INVOKABLE void configureBackground(QObject* background, QObject* screen);
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void targetsChanged();

private Q_SLOTS:
    void onCompositorChanged();

private:
    QVariantList targets_;
};

} // namespace pane::shell
