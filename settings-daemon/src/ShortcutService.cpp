// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/ShortcutService.hpp"

#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/ShortcutClient.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDebug>
#include <QMetaType>

#include <optional>

namespace pane::daemon {
namespace {

// a{sv} values arrive as QStringList for "as"; a QDBusArgument is
// demarshalled in case a caller nests it differently. Any other type is
// rejected instead of being read as an empty list (which would clear the
// action's keys).
std::optional<QStringList> toKeyList(const QVariant& value) {
	if (value.metaType() == QMetaType::fromType<QStringList>()) {
		return value.toStringList();
	}
	if (value.canConvert<QDBusArgument>()) {
		const QDBusArgument argument = value.value<QDBusArgument>();
		if (argument.currentSignature() == QStringLiteral("as")) {
			return qdbus_cast<QStringList>(argument);
		}
	}
	return std::nullopt;
}

} // namespace

ShortcutService::ShortcutService(
	ShortcutClient* client, SettingsStore* store, QObject* parent)
	: QObject{parent}, client_{client}, store_{store},
	  captureWatcher_{new QDBusServiceWatcher{this}} {
	captureWatcher_->setConnection(QDBusConnection::sessionBus());
	captureWatcher_->setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
	connect(captureWatcher_, &QDBusServiceWatcher::serviceUnregistered, this,
		&ShortcutService::handleCallerGone);
	connect(client_, &ShortcutClient::captured, this, [this](const QString& key) {
		stopWatchingCaller();
		emit Captured(key);
	});
	connect(client_, &ShortcutClient::shortcutsChanged, this,
		&ShortcutService::ShortcutsChanged);
}

void ShortcutService::applyStored() {
	const QMap<QString, QStringList> stored = store_->shortcutOverrides();
	if (stored.isEmpty() || client_->setOverrides(stored)) {
		return;
	}
	// One bad entry (a hand-edited file, or a key that became reserved)
	// must not block every other change: keep the entries the compositor
	// accepts one by one, drop the rest and save.
	qWarning() << "Compositor refused the stored shortcut keys;"
			   << "applying them one by one";
	QMap<QString, QStringList> accepted;
	for (auto it = stored.constBegin(); it != stored.constEnd(); ++it) {
		QMap<QString, QStringList> attempt = accepted;
		attempt.insert(it.key(), it.value());
		if (client_->setOverrides(attempt)) {
			accepted = attempt;
		} else {
			qWarning() << "Dropping stored shortcut keys for" << it.key()
					   << it.value();
		}
	}
	if (!client_->setOverrides(accepted)) {
		qWarning() << "Compositor refused the remaining shortcut keys";
		return;
	}
	store_->setShortcutOverrides(accepted);
	if (!store_->save()) {
		qWarning() << "Failed to save shortcut keys";
	}
}

QList<QVariantMap> ShortcutService::GetShortcuts() {
	return client_->listActions();
}

bool ShortcutService::SetShortcuts(const QVariantMap& changes) {
	bool ok = false;
	const QList<QVariantMap> actions = client_->listActions(&ok);
	if (!ok) {
		return false;
	}
	QMap<QString, QStringList> defaults;
	for (const QVariantMap& action : actions) {
		defaults.insert(action.value(QStringLiteral("id")).toString(),
			toKeyList(action.value(QStringLiteral("default_keys")))
				.value_or(QStringList{}));
	}
	QMap<QString, QStringList> overrides = knownOnly(defaults);
	for (auto it = changes.constBegin(); it != changes.constEnd(); ++it) {
		if (!defaults.contains(it.key())) {
			qWarning() << "SetShortcuts: unknown action" << it.key();
			return false;
		}
		const std::optional<QStringList> keys = toKeyList(it.value());
		if (!keys) {
			qWarning() << "SetShortcuts: keys for" << it.key()
					   << "are not a string list";
			return false;
		}
		if (*keys == defaults.value(it.key())) {
			overrides.remove(it.key());
		} else {
			overrides.insert(it.key(), *keys);
		}
	}
	return apply(overrides);
}

bool ShortcutService::ResetShortcut(const QString& id) {
	bool ok = false;
	const QList<QVariantMap> actions = client_->listActions(&ok);
	if (!ok) {
		return false;
	}
	QMap<QString, QStringList> defaults;
	for (const QVariantMap& action : actions) {
		defaults.insert(action.value(QStringLiteral("id")).toString(), {});
	}
	QMap<QString, QStringList> overrides = knownOnly(defaults);
	overrides.remove(id);
	return apply(overrides);
}

QMap<QString, QStringList> ShortcutService::knownOnly(
	const QMap<QString, QStringList>& actions) const {
	// Overrides for actions this compositor does not have (another build
	// added them) are dropped from what is applied and stored.
	QMap<QString, QStringList> overrides = store_->shortcutOverrides();
	for (auto it = overrides.begin(); it != overrides.end();) {
		if (actions.contains(it.key())) {
			++it;
		} else {
			it = overrides.erase(it);
		}
	}
	return overrides;
}

bool ShortcutService::StartCapture() {
	const QString caller = calledFromDBus() ? message().service() : QString{};
	if (!client_->startCapture()) {
		return false;
	}
	stopWatchingCaller();
	if (caller.isEmpty()) {
		return true;
	}
	captureWatcher_->addWatchedService(caller);
	// The caller may have left before the watcher was set up.
	if (!QDBusConnection::sessionBus().interface()->isServiceRegistered(caller)) {
		CancelCapture();
		return false;
	}
	return true;
}

void ShortcutService::CancelCapture() {
	stopWatchingCaller();
	client_->cancelCapture();
}

void ShortcutService::stopWatchingCaller() {
	captureWatcher_->setWatchedServices({});
}

void ShortcutService::handleCallerGone(const QString& name) {
	qInfo() << "Shortcut capture caller" << name << "left; cancelling";
	CancelCapture();
}

bool ShortcutService::apply(const QMap<QString, QStringList>& overrides) {
	if (!client_->setOverrides(overrides)) {
		return false;
	}
	store_->setShortcutOverrides(overrides);
	if (!store_->save()) {
		qWarning() << "Failed to save shortcut keys";
	}
	return true;
}

} // namespace pane::daemon
