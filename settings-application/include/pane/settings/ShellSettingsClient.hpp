#pragma once

#include <QObject>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Shell on the session bus.
// Controls the shell top bar (its screen edge and whether it spans all
// monitors or the primary one) and the shell colour scheme (dark/light). When the daemon is missing, available is
// false and the last known values are kept for display.
class ShellSettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(QString barPosition READ barPosition NOTIFY barPositionChanged)
	Q_PROPERTY(QString barMonitors READ barMonitors NOTIFY barMonitorsChanged)
	Q_PROPERTY(QString colorScheme READ colorScheme NOTIFY colorSchemeChanged)
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
	explicit ShellSettingsClient(QObject* parent = nullptr);

	[[nodiscard]] QString barPosition() const { return barPosition_; }
	[[nodiscard]] QString barMonitors() const { return barMonitors_; }
	[[nodiscard]] QString colorScheme() const { return colorScheme_; }
	[[nodiscard]] bool available() const { return available_; }

	Q_INVOKABLE void refresh();
	Q_INVOKABLE bool setBarPosition(const QString& position);
	Q_INVOKABLE bool setBarMonitors(const QString& monitors);
	Q_INVOKABLE bool setColorScheme(const QString& scheme);

signals:
	void barPositionChanged();
	void barMonitorsChanged();
	void colorSchemeChanged();
	void availableChanged();

private slots:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	bool queryDaemon();
	void setAvailable(bool available);

	QDBusInterface* iface_{nullptr};
	QString barPosition_{QStringLiteral("top")};
	QString barMonitors_{QStringLiteral("primary")};
	QString colorScheme_{QStringLiteral("dark")};
	bool available_{false};
};

} // namespace pane::settings
