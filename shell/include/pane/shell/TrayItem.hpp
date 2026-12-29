// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QObject>
#include <QVariant>

namespace pane::shell {
class TrayItem final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString title MEMBER title NOTIFY changed)
    Q_PROPERTY(QString icon MEMBER icon NOTIFY changed)
    Q_PROPERTY(bool menuOnly MEMBER menuOnly NOTIFY changed)
    Q_PROPERTY(bool hasMenu READ hasMenu NOTIFY changed)
    Q_PROPERTY(QVariantList entries MEMBER entries NOTIFY menuChanged)
public:
    TrayItem(const QString& serviceName, const QString& objectPath, QObject* parent);
    bool hasMenu() const { return menuPath.size() > 1; }
    bool visible = false;
    Q_INVOKABLE void invoke(const QString& action, int x, int y);
    Q_INVOKABLE void loadMenu(int id);
    Q_INVOKABLE void trigger(int id);
    Q_INVOKABLE void closeMenu();
Q_SIGNALS:
    void changed();
    void visibilityChanged();
    void removed();
    void menuChanged();
    void menuFailed();
private Q_SLOTS:
    void refresh();
    void reload();
private:
    void readLayout(int request);
    QString service, path, title, icon, menuPath;
    bool menuOnly = false;
    QVariantList entries;
    int parentId = -1;
    int revision = 0;
    int menuRevision = 0;
};
}
