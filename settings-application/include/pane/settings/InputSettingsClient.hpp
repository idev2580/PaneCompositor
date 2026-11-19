#pragma once

#include <QObject>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Inputs on the session bus.
// A single global touchpad policy today; per-device settings stay a
// future extension. When the daemon is missing, available is false and
// the last known value is kept for display.
class InputSettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool tapToClick READ tapToClick NOTIFY tapToClickChanged)
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
	explicit InputSettingsClient(QObject* parent = nullptr);

	[[nodiscard]] bool tapToClick() const { return tapToClick_; }
	[[nodiscard]] bool available() const { return available_; }

	Q_INVOKABLE void refresh();
	Q_INVOKABLE bool setTapToClick(bool enabled);

signals:
	void tapToClickChanged();
	void availableChanged();

private slots:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	bool queryDaemon();
	void setAvailable(bool available);

	QDBusInterface* iface_{nullptr};
	bool tapToClick_{true};
	bool available_{false};
};

} // namespace pane::settings
