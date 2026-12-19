#pragma once
#include <QObject>
#include <QString>
class QDBusInterface;
namespace pane::polkit {
// Read-only view of the colour scheme stored by the settings daemon
// (org.pane.Settings.Shell GetColorScheme/GetMainColor), so the
// authentication dialog uses the shell's colours (requirement 23).
// Without a daemon it keeps the defaults, dark and purple: the dialog
// must still appear when the settings plane is down.
class ColorSchemeClient final : public QObject {
    Q_OBJECT
    // "dark" or "light".
    Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged)
    // "purple" or "blue".
    Q_PROPERTY(QString mainColor READ mainColor NOTIFY mainColorChanged)
public:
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
    QDBusInterface* iface_{nullptr};
    QString colorScheme_{QStringLiteral("dark")};
    QString mainColor_{QStringLiteral("purple")};
};
}
