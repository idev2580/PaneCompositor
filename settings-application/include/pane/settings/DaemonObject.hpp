// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusMessage>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>

class QDBusInterface;

namespace pane::settings {

// QML access to one org.pane.Settings.<name> object of the settings
// daemon, for the Network, Bluetooth, Sound and Brightness pages. Those
// pages call the daemon methods listed in docs/controls/QuickControlsDbus.md
// by name, through one DaemonObject each; replies are converted to plain QML values (a{sv} to an object,
// aa{sv} to an array of objects). Every daemon signal named in signalNames
// is forwarded as daemonSignal(name, arguments), and `available` follows
// the daemon's presence on the session bus.
class DaemonObject : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
	// name: object under /org/pane/Settings, e.g. "Network".
	// signalNames: daemon signals to forward, e.g. {"ConnectionsChanged"}.
	DaemonObject(const QString& name, const QStringList& signalNames,
		QObject* parent = nullptr);

	[[nodiscard]] bool available() const { return available_; }

	// Blocking call; returns the first reply value, or undefined on error.
	Q_INVOKABLE QVariant call(const QString& method, const QVariantList& args = {});
	// Non-blocking call (for replies that can take long, such as a
	// password read from the keychain). The reply arrives as
	// replied(tag, value, error); error is empty on success.
	Q_INVOKABLE void callLater(const QString& tag, const QString& method,
		const QVariantList& args = {});

	// Converts a D-Bus reply value to QML values. Public for the tests.
	static QVariant toQml(const QVariant& value);
	// Converts QML values for sending: arrays of strings become string
	// lists ("as" rather than "av", which the daemon reads as text lists).
	static QVariant fromQml(const QVariant& value);

signals:
	void availableChanged();
	void daemonSignal(const QString& name, const QVariantList& arguments);
	void replied(const QString& tag, const QVariant& value, const QString& error);
	// The daemon (re)appeared: pages re-read everything they show.
	void restarted();

private slots:
	void onSignal(const QDBusMessage& message);
	void onServiceOwnerChanged(const QString& service, const QString& oldOwner,
		const QString& newOwner);

private:
	void setAvailable(bool available);
	[[nodiscard]] QString path() const;
	[[nodiscard]] QString interfaceName() const;
	static QVariantList fromQmlList(const QVariantList& args);
	// args for method, converted to its parameter types.
	QVariantList arguments(const QString& method, const QVariantList& args);

	QDBusInterface* iface_{nullptr};
	QString name_;
	QStringList signalNames_;
	bool available_{false};
};

} // namespace pane::settings
