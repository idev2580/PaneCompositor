#include "pane/daemon/PowerService.hpp"

#include "pane/daemon/PowerClient.hpp"
#include "pane/daemon/SettingsStore.hpp"

#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* powerButtonKey = "power_button";
constexpr const char* lidCloseKey = "lid_close";
constexpr const char* defaultAction = "system";

QString storedAction(const SettingsStore* store, const char* key,
	const QStringList& allowed) {
	const QString value = store->powerConfig()
							  .value(QString::fromLatin1(key),
								  QString::fromLatin1(defaultAction))
							  .toString();
	// A hand-edited or outdated file falls back to the default.
	return allowed.contains(value) ? value : QString::fromLatin1(defaultAction);
}

} // namespace

PowerService::PowerService(
	PowerClient* client, SettingsStore* store, QObject* parent)
	: QObject{parent}, client_{client}, store_{store} {}

QStringList PowerService::powerButtonActions() {
	return {QStringLiteral("system"), QStringLiteral("screen_off")};
}

QStringList PowerService::lidCloseActions() {
	return {QStringLiteral("system"), QStringLiteral("screen_off"),
		QStringLiteral("ignore")};
}

void PowerService::applyStored() {
	if (!client_) {
		return;
	}
	if (!client_->setPowerButtonAction(GetPowerButtonAction())) {
		qWarning() << "Could not apply the stored power button action";
	}
	if (!client_->setLidCloseAction(GetLidCloseAction())) {
		qWarning() << "Could not apply the stored lid close action";
	}
}

QString PowerService::GetPowerButtonAction() {
	return storedAction(store_, powerButtonKey, powerButtonActions());
}

bool PowerService::SetPowerButtonAction(const QString& action) {
	if (!powerButtonActions().contains(action)) {
		return false;
	}
	store_->updatePowerConfig(
		QVariantMap{{QString::fromLatin1(powerButtonKey), action}});
	store_->save();
	if (client_ && !client_->setPowerButtonAction(action)) {
		qWarning() << "Stored power button action" << action
				   << "but the compositor did not apply it";
	}
	emit PowerButtonActionChanged();
	return true;
}

QString PowerService::GetLidCloseAction() {
	return storedAction(store_, lidCloseKey, lidCloseActions());
}

bool PowerService::SetLidCloseAction(const QString& action) {
	if (!lidCloseActions().contains(action)) {
		return false;
	}
	store_->updatePowerConfig(
		QVariantMap{{QString::fromLatin1(lidCloseKey), action}});
	store_->save();
	if (client_ && !client_->setLidCloseAction(action)) {
		qWarning() << "Stored lid close action" << action
				   << "but the compositor did not apply it";
	}
	emit LidCloseActionChanged();
	return true;
}

} // namespace pane::daemon
