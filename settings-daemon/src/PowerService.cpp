// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/PowerService.hpp"

#include "pane/daemon/PowerClient.hpp"
#include "pane/daemon/SettingsStore.hpp"

#include <QDebug>

namespace pane::daemon {
namespace {

constexpr const char* powerButtonKey = "power_button";
constexpr const char* lidCloseKey = "lid_close";
constexpr const char* defaultAction = "system";
constexpr const char* screenOffTimeoutKey = "screen_off_timeout";
constexpr const char* autoSuspendTimeoutKey = "auto_suspend_timeout";
constexpr const char* showBatteryPercentageKey = "show_battery_percentage";
// One day: a longer automatic screen off or suspend is no different from never.
constexpr uint maxScreenOffTimeout = 24U * 60U * 60U;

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
	if (!client_->setScreenOffTimeout(GetScreenOffTimeout())) {
		qWarning() << "Could not apply the stored screen off timeout";
	}
	if (!client_->setAutoSuspendTimeout(GetAutoSuspendTimeout())) {
		qWarning() << "Could not apply the stored auto suspend timeout";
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

uint PowerService::GetScreenOffTimeout() {
	bool ok = false;
	const uint seconds = store_->powerConfig()
							 .value(QString::fromLatin1(screenOffTimeoutKey), 0)
							 .toUInt(&ok);
	return ok && seconds <= maxScreenOffTimeout ? seconds : 0;
}

bool PowerService::SetScreenOffTimeout(uint seconds) {
	if (seconds > maxScreenOffTimeout) {
		return false;
	}
	store_->updatePowerConfig(
		QVariantMap{{QString::fromLatin1(screenOffTimeoutKey), seconds}});
	store_->save();
	if (client_ && !client_->setScreenOffTimeout(seconds)) {
		qWarning() << "Stored screen off timeout" << seconds
				   << "but the compositor did not apply it";
	}
	emit ScreenOffTimeoutChanged();
	return true;
}

uint PowerService::GetAutoSuspendTimeout() {
	bool ok = false;
	const uint seconds =
		store_->powerConfig()
			.value(QString::fromLatin1(autoSuspendTimeoutKey), 0)
			.toUInt(&ok);
	return ok && seconds <= maxScreenOffTimeout ? seconds : 0;
}

bool PowerService::SetAutoSuspendTimeout(uint seconds) {
	if (seconds > maxScreenOffTimeout) {
		return false;
	}
	store_->updatePowerConfig(
		QVariantMap{{QString::fromLatin1(autoSuspendTimeoutKey), seconds}});
	store_->save();
	if (client_ && !client_->setAutoSuspendTimeout(seconds)) {
		qWarning() << "Stored auto suspend timeout" << seconds
				   << "but the compositor did not apply it";
	}
	emit AutoSuspendTimeoutChanged();
	return true;
}

bool PowerService::GetShowBatteryPercentage() {
	const QVariant value = store_->powerConfig().value(
		QString::fromLatin1(showBatteryPercentageKey));
	return value.isValid() && value.typeId() == QMetaType::Bool
		? value.toBool()
		: true;
}

bool PowerService::SetShowBatteryPercentage(bool show) {
	if (GetShowBatteryPercentage() == show &&
		store_->powerConfig().contains(
			QString::fromLatin1(showBatteryPercentageKey))) {
		return true;
	}
	store_->updatePowerConfig(
		QVariantMap{{QString::fromLatin1(showBatteryPercentageKey), show}});
	store_->save();
	emit ShowBatteryPercentageChanged();
	return true;
}

} // namespace pane::daemon
