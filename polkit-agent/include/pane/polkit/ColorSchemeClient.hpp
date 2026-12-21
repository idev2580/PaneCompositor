// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QString>
namespace pane::polkit {
// Read-only view of the colour scheme stored by the settings daemon
// (org.pane.Settings.Shell GetColorScheme/GetMainColor), so the
// authentication dialog uses the shell's colours (requirement 23).
// Without a daemon it keeps the defaults, dark and purple: the dialog
// must still appear when the settings plane is down. Reads do not wait
// for the daemon: a busy daemon must never hold up the agent.
class ColorSchemeClient final : public QObject {
    Q_OBJECT
    // "dark" or "light".
    Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged)
    // "purple" or "blue".
    Q_PROPERTY(QString mainColor READ mainColor NOTIFY mainColorChanged)
public:
    // Subscribes to the change signals; call refresh() for the first read
    // (main.cpp does so once the agent is registered with polkit).
    explicit ColorSchemeClient(QObject* parent = nullptr);
    QString colorScheme() const { return colorScheme_; }
    QString mainColor() const { return mainColor_; }
    Q_INVOKABLE void refresh();
Q_SIGNALS:
    void colorSchemeChanged();
    void mainColorChanged();
private Q_SLOTS:
    void onDaemonChanged();
    void onServiceOwnerChanged(const QString& name, const QString& oldOwner, const QString& newOwner);
private:
    void read(const QString& method);
    QString colorScheme_{QStringLiteral("dark")};
    QString mainColor_{QStringLiteral("purple")};
};
}
