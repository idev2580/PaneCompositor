// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QRect>
#include <QVariantList>
class QDBusInterface;
namespace pane::shell {
class ShellSettings;
// Decides which screens get a top bar and with what orientation. Each
// target entry is {screen: QScreen*, name, portrait, width, height}. The monitor
// mode comes only from the settings daemon: while it is unknown there
// are no targets (no bars) rather than assumed ones. Portrait and width
// come from the compositor output data (mode size + transform), so
// rotation is honored even when Qt keeps reporting unrotated geometry;
// live Qt screen geometry is the fallback when the compositor API is
// unreachable. Also bridges bar windows to their layer-shell configuration.
class BarScreens final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList targets READ targets NOTIFY targetsChanged)
public:
    explicit BarScreens(ShellSettings* settings, QObject* parent = nullptr);
    QVariantList targets() const { return targets_; }
    // Mode sizes are unrotated: 90/270-degree transforms swap the axes.
    static bool effectivePortrait(int width, int height, unsigned transform);
    // Logical bar width from physical mode dimensions, transform and output scale.
    static int effectiveLogicalWidth(int width, int height, unsigned transform, double scale);
    // Compositor primary matched by connector name wins; Qt primary is
    // the fallback. The result is always valid for non-empty names.
    static int primaryIndex(const QStringList& screenNames, const QString& compositorPrimary, int qtPrimary);
    Q_INVOKABLE void configureBar(QObject* bar, QObject* screen);
    Q_INVOKABLE bool configureHint(QObject* bar, QObject* hint, QRect output, QRect rect, const QString& edge);
    Q_INVOKABLE void updateInput(QObject* bar);
    Q_INVOKABLE void repositionBar(QObject* bar);
    Q_INVOKABLE void refresh();
Q_SIGNALS:
    void targetsChanged();
private Q_SLOTS:
    void onCompositorChanged();
    void onCompositorOutputChanged(const QString& name);
private:
    struct OutputInfo {
        int width{};
        int height{};
        unsigned transform{};
        double scale{1.0};
        bool known{};
    };
    OutputInfo outputInfo(const QString& name);
    QString compositorPrimary();
    ShellSettings* settings_;
    QDBusInterface* display_{nullptr};
    QVariantList targets_;
};
}
