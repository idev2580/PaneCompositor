#include "pane/daemon/InputService.hpp"

#include "pane/daemon/InputClient.hpp"
#include "pane/daemon/SettingsStore.hpp"

namespace pane::daemon {
namespace {

constexpr const char* tapToClickKey = "tap_to_click";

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

} // namespace pane::daemon
