// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Shortcuts on the session bus
// (docs/design/Shortcuts.md). `shortcuts` lists every action as
// {id, label, default_keys, keys}; keys use the compositor's text form
// ("Ctrl+Alt+Shift+Super+<keysym name>").
class ShortcutSettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(QVariantList shortcuts READ shortcuts NOTIFY shortcutsChanged)
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)
	Q_PROPERTY(bool capturing READ capturing NOTIFY capturingChanged)

public:
	explicit ShortcutSettingsClient(QObject* parent = nullptr);

	[[nodiscard]] QVariantList shortcuts() const { return shortcuts_; }
	[[nodiscard]] bool available() const { return available_; }
	[[nodiscard]] bool capturing() const { return capturing_; }

	Q_INVOKABLE void refresh();
	// changes: {action id: key list}; applied together or not at all.
	Q_INVOKABLE bool setShortcuts(const QVariantMap& changes);
	Q_INVOKABLE bool resetShortcut(const QString& id);
	// The compositor reads the next key combination itself (shortcuts are
	// paused meanwhile) and reports it through captured().
	Q_INVOKABLE bool startCapture();
	Q_INVOKABLE void cancelCapture();

signals:
	void shortcutsChanged();
	void availableChanged();
	void capturingChanged();
	// Empty key: the capture was cancelled.
	void captured(const QString& key);

private slots:
	void onShortcutsChanged();
	void onCaptured(const QString& key);
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	void setAvailable(bool available);
	void setCapturing(bool capturing);
	// Ends a running capture and reports it as cancelled.
	void endCapture();

	QDBusInterface* iface_{nullptr};
	QVariantList shortcuts_;
	bool available_{false};
	bool capturing_{false};
};

} // namespace pane::settings
