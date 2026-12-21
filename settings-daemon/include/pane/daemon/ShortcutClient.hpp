// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class QDBusInterface;

namespace pane::daemon {

// Blocking client for org.pane.Compositor.Shortcuts on the session bus
// (docs/design/Shortcuts.md). Like InputClient, calls run on the caller's
// thread and the compositor answers from its own main loop.
class ShortcutClient : public QObject {
	Q_OBJECT

public:
	explicit ShortcutClient(QObject* parent = nullptr);

	void subscribe();

	// Every action as {id, label, default_keys, keys}. Empty with *ok
	// false when the compositor did not answer.
	QList<QVariantMap> listActions(bool* ok = nullptr);
	// Replaces every override at once; false when the compositor refused.
	bool setOverrides(const QMap<QString, QStringList>& overrides);
	bool startCapture();
	void cancelCapture();

signals:
	// Empty key: the capture was cancelled.
	void captured(const QString& key);
	void shortcutsChanged();

private:
	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
