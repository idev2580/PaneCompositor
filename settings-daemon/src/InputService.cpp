// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/daemon/InputService.hpp"

#include "pane/daemon/InputClient.hpp"
#include "pane/daemon/SettingsStore.hpp"
#include "pane/daemon/VirtualKeyboardCatalog.hpp"

namespace pane::daemon {
namespace {

constexpr const char* tapToClickKey = "tap_to_click";
constexpr const char* touchpadNaturalScrollKey = "touchpad_natural_scroll";
constexpr const char* mouseNaturalScrollKey = "mouse_natural_scroll";
constexpr const char* virtualKeyboardKey = "virtual_keyboard";
constexpr const char* oskModeKey = "osk_mode";
constexpr const char* keyRemapsKey = "key_remaps";

bool isValidOskMode(const QString& mode) {
	return mode == QStringLiteral("disabled") ||
		mode == QStringLiteral("auto") ||
		mode == QStringLiteral("enabled") ||
		mode == QStringLiteral("pinned");
}

} // namespace

InputService::InputService(
	InputClient* client, SettingsStore* store, QObject* parent)
	: QObject{parent}, client_{client}, store_{store} {}

bool InputService::GetTapToClick() {
	bool ok = false;
	const bool live = client_->tapToClick(&ok);
	if (ok) {
		return live;
	}
	return store_->inputConfig()
		.value(QString::fromLatin1(tapToClickKey), true)
		.toBool();
}

bool InputService::SetTapToClick(bool enabled) {
	store_->updateInputConfig(
		QVariantMap{{QString::fromLatin1(tapToClickKey), enabled}});
	store_->save();
	const bool applied = client_->setTapToClick(enabled);
	if (applied) {
		emit TapToClickChanged();
	}
	return applied;
}

bool InputService::GetTouchpadNaturalScroll() {
	bool ok = false;
	const bool live = client_->touchpadNaturalScroll(&ok);
	if (ok) {
		return live;
	}
	return store_->inputConfig()
		.value(QString::fromLatin1(touchpadNaturalScrollKey), false)
		.toBool();
}

bool InputService::SetTouchpadNaturalScroll(bool enabled) {
	store_->updateInputConfig(
		QVariantMap{{QString::fromLatin1(touchpadNaturalScrollKey), enabled}});
	if (!store_->save()) return false;
	return client_->setTouchpadNaturalScroll(enabled);
}

bool InputService::GetMouseNaturalScroll() {
	bool ok = false;
	const bool live = client_->mouseNaturalScroll(&ok);
	if (ok) {
		return live;
	}
	return store_->inputConfig()
		.value(QString::fromLatin1(mouseNaturalScrollKey), false)
		.toBool();
}

bool InputService::SetMouseNaturalScroll(bool enabled) {
	store_->updateInputConfig(
		QVariantMap{{QString::fromLatin1(mouseNaturalScrollKey), enabled}});
	if (!store_->save()) return false;
	return client_->setMouseNaturalScroll(enabled);
}

QString InputService::GetVirtualKeyboard() {
	bool ok = false;
	const QString live = client_->virtualKeyboard(&ok);
	if (ok) {
		return live;
	}
	return store_->inputConfig()
		.value(QString::fromLatin1(virtualKeyboardKey))
		.toString();
}

bool InputService::SetVirtualKeyboard(const QString& desktopPath) {
	if (!desktopPath.isEmpty()) {
		const QList<QVariantMap> available = VirtualKeyboardCatalog::list();
		bool found = false;
		for (const QVariantMap& entry : available) {
			if (entry.value(QStringLiteral("id")).toString() == desktopPath) {
				found = true;
				break;
			}
		}
		if (!found) {
			return false;
		}
	}
	store_->updateInputConfig(
		QVariantMap{{QString::fromLatin1(virtualKeyboardKey), desktopPath}});
	store_->save();
	const bool applied = client_->setVirtualKeyboard(desktopPath);
	if (applied) {
		emit VirtualKeyboardChanged();
	}
	return applied;
}

QList<QVariantMap> InputService::ListVirtualKeyboards() {
	return VirtualKeyboardCatalog::list();
}

QString InputService::GetOskMode() {
	bool ok = false;
	const QString live = client_->oskMode(&ok);
	if (ok && isValidOskMode(live)) {
		return live;
	}
	const QString stored = store_->inputConfig()
		.value(QString::fromLatin1(oskModeKey), QStringLiteral("auto"))
		.toString();
	return isValidOskMode(stored) ? stored : QStringLiteral("auto");
}

bool InputService::SetOskMode(const QString& mode) {
	if (!isValidOskMode(mode)) {
		return false;
	}
	store_->updateInputConfig(
		QVariantMap{{QString::fromLatin1(oskModeKey), mode}});
	store_->save();
	const bool applied = client_->setOskMode(mode);
	if (applied) {
		emit OskModeChanged();
	}
	return applied;
}

bool InputService::GetHasPhysicalKeyboard() {
	return client_->hasPhysicalKeyboard();
}

QVariantMap InputService::GetKeyRemaps() {
	bool ok = false;
	const QVariantMap live = client_->keyRemaps(&ok);
	if (ok) {
		return live;
	}
	return store_->inputConfig()
		.value(QString::fromLatin1(keyRemapsKey))
		.toMap();
}

bool InputService::SetKeyRemaps(const QVariantMap& remaps) {
	QVariantMap normalized;
	for (auto it = remaps.constBegin(); it != remaps.constEnd(); ++it) {
		if (it.key().isEmpty() ||
			it.value().metaType().id() != QMetaType::QString) {
			return false;
		}
		const QString target = it.value().toString();
		if (target.isEmpty()) {
			return false;
		}
		normalized.insert(it.key(), target);
	}
	if (!client_->setKeyRemaps(normalized)) {
		return false;
	}
	store_->updateInputConfig(
		QVariantMap{{QString::fromLatin1(keyRemapsKey), normalized}});
	store_->save();
	emit KeyRemapsChanged();
	return true;
}

} // namespace pane::daemon
