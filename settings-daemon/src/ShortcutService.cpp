#include "pane/daemon/ShortcutService.hpp"

#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/ShortcutClient.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDebug>

namespace pane::daemon {
namespace {

// a{sv} values arrive as the plain type for "as"; a QDBusArgument is
// demarshalled in case a caller nests it differently.
QStringList toKeyList(const QVariant& value) {
	if (value.canConvert<QDBusArgument>()) {
		return qdbus_cast<QStringList>(value.value<QDBusArgument>());
	}
	return value.toStringList();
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
	if (stored.isEmpty()) {
		return;
	}
	if (!client_->setOverrides(stored)) {
		qWarning() << "Compositor refused the stored shortcut keys;"
				   << "defaults stay active";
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
			toKeyList(action.value(QStringLiteral("default_keys"))));
	}
	QMap<QString, QStringList> overrides = store_->shortcutOverrides();
	for (auto it = changes.constBegin(); it != changes.constEnd(); ++it) {
		if (!defaults.contains(it.key())) {
			qWarning() << "SetShortcuts: unknown action" << it.key();
			return false;
		}
		const QStringList keys = toKeyList(it.value());
		if (keys == defaults.value(it.key())) {
			overrides.remove(it.key());
		} else {
			overrides.insert(it.key(), keys);
		}
	}
	return apply(overrides);
}

bool ShortcutService::ResetShortcut(const QString& id) {
	QMap<QString, QStringList> overrides = store_->shortcutOverrides();
	if (!overrides.contains(id)) {
		return true;
	}
	overrides.remove(id);
	return apply(overrides);
}

bool ShortcutService::StartCapture() {
	if (!client_->startCapture()) {
		return false;
	}
	stopWatchingCaller();
	if (calledFromDBus()) {
		captureWatcher_->addWatchedService(message().service());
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
