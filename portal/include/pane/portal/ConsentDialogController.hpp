// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

#include <cstdint>
#include <functional>

namespace pane::portal {

struct ConsentPrompt {
	QString mode; // "screencast", "remotedesktop", "screenshot"
	QString appId;
	bool askScreenCast{};
	bool allowMonitors{true};
	bool allowWindows{true};
	bool askRemoteDesktop{};
	std::uint32_t requestedDevices{};
	bool allowPersist{};
	QVariantList monitors; // [{id, label}]
	QVariantList windows;  // [{id, label, appId}]
};

struct ConsentResult {
	bool accepted{};
	QString sourceKind;   // "monitor" or "window"
	QString sourceTarget; // output name or toplevel identifier
	QString sourceLabel;
	std::uint32_t grantedDevices{};
	bool rememberPermission{};
};

// State model bound to ConsentDialog.qml for ScreenCast, RemoteDesktop, and
// interactive Screenshot user consent.
class ConsentDialogController final : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool active READ active NOTIFY changed)
	Q_PROPERTY(QString mode READ mode NOTIFY changed)
	Q_PROPERTY(QString appId READ appId NOTIFY changed)
	Q_PROPERTY(bool askScreenCast READ askScreenCast NOTIFY changed)
	Q_PROPERTY(bool allowMonitors READ allowMonitors NOTIFY changed)
	Q_PROPERTY(bool allowWindows READ allowWindows NOTIFY changed)
	Q_PROPERTY(bool askRemoteDesktop READ askRemoteDesktop NOTIFY changed)
	Q_PROPERTY(bool allowKeyboard READ allowKeyboard NOTIFY changed)
	Q_PROPERTY(bool allowPointer READ allowPointer NOTIFY changed)
	Q_PROPERTY(bool allowTouch READ allowTouch NOTIFY changed)
	Q_PROPERTY(bool allowPersist READ allowPersist NOTIFY changed)
	Q_PROPERTY(QVariantList monitors READ monitors NOTIFY changed)
	Q_PROPERTY(QVariantList windows READ windows NOTIFY changed)

public:
	using Callback = std::function<void(const ConsentResult&)>;

	explicit ConsentDialogController(QObject* parent = nullptr);

	bool startPrompt(const ConsentPrompt& prompt, Callback onDone);
	void cancel();

	[[nodiscard]] bool active() const noexcept { return active_; }
	[[nodiscard]] QString mode() const { return prompt_.mode; }
	[[nodiscard]] QString appId() const { return prompt_.appId; }
	[[nodiscard]] bool askScreenCast() const noexcept {
		return prompt_.askScreenCast;
	}
	[[nodiscard]] bool allowMonitors() const noexcept {
		return prompt_.allowMonitors;
	}
	[[nodiscard]] bool allowWindows() const noexcept {
		return prompt_.allowWindows;
	}
	[[nodiscard]] bool askRemoteDesktop() const noexcept {
		return prompt_.askRemoteDesktop;
	}
	[[nodiscard]] bool allowKeyboard() const noexcept;
	[[nodiscard]] bool allowPointer() const noexcept;
	[[nodiscard]] bool allowTouch() const noexcept;
	[[nodiscard]] bool allowPersist() const noexcept {
		return prompt_.allowPersist;
	}
	[[nodiscard]] QVariantList monitors() const { return prompt_.monitors; }
	[[nodiscard]] QVariantList windows() const { return prompt_.windows; }

	Q_INVOKABLE void accept(const QString& sourceKind,
		const QString& sourceTarget, const QString& sourceLabel,
		bool keyboard, bool pointer, bool touch, bool remember);
	Q_INVOKABLE void reject();

Q_SIGNALS:
	void changed();

private:
	void finish(const ConsentResult& result);

	bool active_{};
	ConsentPrompt prompt_;
	Callback callback_;
};

} // namespace pane::portal
