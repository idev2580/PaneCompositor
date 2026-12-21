// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QDBusContext>
#include <QList>
#include <QMap>
#include <QStringList>
#include <QObject>
#include <QString>
#include <QVariantMap>

class QDBusServiceWatcher;

namespace pane::daemon {

class SettingsStore;
class ShortcutClient;

// Session-bus policy endpoint: org.pane.Settings.Shortcuts at
// /org/pane/Settings/Shortcuts (docs/design/Shortcuts.md). The compositor
// owns the action list and the defaults; this service stores the keys the
// user changed and applies them.
class ShortcutService : public QObject, protected QDBusContext {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Shortcuts")

public:
	ShortcutService(ShortcutClient* client, SettingsStore* store,
		QObject* parent = nullptr);

	// Sends every stored override to the compositor (startup).
	void applyStored();

public slots:
	QList<QVariantMap> GetShortcuts();
	// changes: {action id: key list}. Lists equal to the defaults drop the
	// stored override. All changes apply together or not at all.
	bool SetShortcuts(const QVariantMap& changes);
	bool ResetShortcut(const QString& id);
	bool StartCapture();
	void CancelCapture();

signals:
	void Captured(const QString& key);
	void ShortcutsChanged();

private:
	void stopWatchingCaller();
	void handleCallerGone(const QString& name);
	bool apply(const QMap<QString, QStringList>& overrides);
	// The stored overrides limited to the action IDs in `actions`.
	[[nodiscard]] QMap<QString, QStringList> knownOnly(
		const QMap<QString, QStringList>& actions) const;

	ShortcutClient* client_;
	SettingsStore* store_;
	// Watches the program that started a capture; when it leaves the bus
	// the capture is cancelled.
	QDBusServiceWatcher* captureWatcher_;
};

} // namespace pane::daemon
