// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/portal/ConsentDialogController.hpp"

#include "pane/portal/PortalTypes.hpp"

namespace pane::portal {

ConsentDialogController::ConsentDialogController(QObject* parent)
	: QObject{parent} {}

bool ConsentDialogController::startPrompt(
	const ConsentPrompt& prompt, Callback onDone) {
	if (active_) {
		return false;
	}
	prompt_ = prompt;
	callback_ = std::move(onDone);
	active_ = true;
	Q_EMIT changed();
	return true;
}

void ConsentDialogController::cancel() {
	if (!active_) {
		return;
	}
	finish(ConsentResult{});
}

bool ConsentDialogController::allowKeyboard() const noexcept {
	return (prompt_.requestedDevices & RemoteDeviceMask::Keyboard) != 0U;
}

bool ConsentDialogController::allowPointer() const noexcept {
	return (prompt_.requestedDevices & RemoteDeviceMask::Pointer) != 0U;
}

bool ConsentDialogController::allowTouch() const noexcept {
	return (prompt_.requestedDevices & RemoteDeviceMask::Touch) != 0U;
}

void ConsentDialogController::accept(const QString& sourceKind,
	const QString& sourceTarget, const QString& sourceLabel, bool keyboard,
	bool pointer, bool touch, bool remember) {
	if (!active_) {
		return;
	}
	ConsentResult result;
	result.accepted = true;
	result.sourceKind = sourceKind;
	result.sourceTarget = sourceTarget;
	result.sourceLabel = sourceLabel;
	std::uint32_t devices = 0U;
	if (keyboard && allowKeyboard()) {
		devices |= RemoteDeviceMask::Keyboard;
	}
	if (pointer && allowPointer()) {
		devices |= RemoteDeviceMask::Pointer;
	}
	if (touch && allowTouch()) {
		devices |= RemoteDeviceMask::Touch;
	}
	result.grantedDevices = devices;
	result.rememberPermission = remember && prompt_.allowPersist;
	finish(result);
}

void ConsentDialogController::reject() {
	cancel();
}

void ConsentDialogController::finish(const ConsentResult& result) {
	active_ = false;
	auto cb = std::move(callback_);
	callback_ = nullptr;
	Q_EMIT changed();
	if (cb) {
		cb(result);
	}
}

} // namespace pane::portal
