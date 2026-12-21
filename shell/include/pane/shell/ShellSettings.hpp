// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QVariantMap>
#include <QObject>
#include <QUrl>
class QDBusInterface;
namespace pane::shell {
// Read-only QML-facing client for org.pane.Settings.Shell on the session
// bus. The settings daemon is the single source of truth: values stay
// empty until the daemon provides them, and a daemon that never answers
// is reported loudly instead of being papered over with defaults. Once
// values arrive they are kept across daemon restarts (provenance stays
// the daemon), and live changes apply through the change signals.
class ShellSettings final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap transparency READ transparency NOTIFY transparencyChanged)
    Q_PROPERTY(QString barPosition READ barPosition NOTIFY barPositionChanged)
    Q_PROPERTY(QString barMonitors READ barMonitors NOTIFY barMonitorsChanged)
    // "dark" or "light" (requirement 23); empty until the daemon answers.
    Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged)
    // "purple" or "blue"; empty until the daemon answers.
    Q_PROPERTY(QString mainColor READ mainColor NOTIFY mainColorChanged)
    Q_PROPERTY(QString wallpaperType READ wallpaperType NOTIFY wallpaperChanged)
    Q_PROPERTY(QString wallpaperPath READ wallpaperPath NOTIFY wallpaperChanged)
    Q_PROPERTY(QUrl wallpaperSource READ wallpaperSource NOTIFY wallpaperChanged)
    Q_PROPERTY(QString wallpaperColor READ wallpaperColor NOTIFY wallpaperChanged)
    Q_PROPERTY(QString wallpaperFit READ wallpaperFit NOTIFY wallpaperChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
public:
    QVariantMap transparency() const { return transparency_; }
    explicit ShellSettings(QObject* parent = nullptr);
    QString barPosition() const { return barPosition_; }
    QString barMonitors() const { return barMonitors_; }
    QString colorScheme() const { return colorScheme_; }
    QString mainColor() const { return mainColor_; }
    QString wallpaperType() const { return wallpaperType_; }
    QString wallpaperPath() const { return wallpaperPath_; }
    QUrl wallpaperSource() const;
    QString wallpaperColor() const { return wallpaperColor_; }
    QString wallpaperFit() const { return wallpaperFit_; }
    bool available() const { return available_; }
    Q_INVOKABLE void refresh();
Q_SIGNALS:
    void transparencyChanged();
    void barPositionChanged();
    void barMonitorsChanged();
    void colorSchemeChanged();
    void mainColorChanged();
    void wallpaperChanged();
    void availableChanged();
private Q_SLOTS:
    void onDaemonChanged();
    void onServiceOwnerChanged(const QString& name, const QString& oldOwner, const QString& newOwner);
private:
    QVariantMap transparency_;
    bool queryDaemon();
    void queryColorScheme();
    void queryWallpaper();
    void setAvailable(bool available);
    QDBusInterface* iface_{nullptr};
    QString barPosition_;
    QString barMonitors_;
    QString colorScheme_;
    QString mainColor_;
    QString wallpaperType_{QStringLiteral("color")};
    QString wallpaperPath_;
    QString wallpaperColor_{QStringLiteral("#17122b")};
    QString wallpaperFit_{QStringLiteral("cover")};
    bool available_{false};
};
}
