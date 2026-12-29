// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class QDBusInterface;

namespace pane::settings {

// QML-facing client for org.pane.Settings.Inputs on the session bus.
// Global touchpad and mouse policies; per-device settings stay a
// future extension. When the daemon is missing, available is false and
// the last known value is kept for display.
class InputSettingsClient : public QObject {
	Q_OBJECT
	Q_PROPERTY(bool tapToClick READ tapToClick NOTIFY tapToClickChanged)
	Q_PROPERTY(bool touchpadNaturalScroll READ touchpadNaturalScroll NOTIFY touchpadNaturalScrollChanged)
	Q_PROPERTY(bool mouseNaturalScroll READ mouseNaturalScroll NOTIFY mouseNaturalScrollChanged)
	Q_PROPERTY(QString virtualKeyboard READ virtualKeyboard NOTIFY
			virtualKeyboardChanged)
	Q_PROPERTY(QVariantList virtualKeyboards READ virtualKeyboards NOTIFY
			virtualKeyboardsChanged)
	Q_PROPERTY(QVariantMap keyRemaps READ keyRemaps NOTIFY keyRemapsChanged)
	Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
	explicit InputSettingsClient(QObject* parent = nullptr);

	[[nodiscard]] bool tapToClick() const { return tapToClick_; }
	[[nodiscard]] bool touchpadNaturalScroll() const { return touchpadNaturalScroll_; }
	[[nodiscard]] bool mouseNaturalScroll() const { return mouseNaturalScroll_; }
	[[nodiscard]] QString virtualKeyboard() const { return virtualKeyboard_; }
	[[nodiscard]] QVariantList virtualKeyboards() const {
		return virtualKeyboards_;
	}
	[[nodiscard]] QVariantMap keyRemaps() const { return keyRemaps_; }
	[[nodiscard]] bool available() const { return available_; }

	Q_INVOKABLE void refresh();
	Q_INVOKABLE bool setTapToClick(bool enabled);
	Q_INVOKABLE bool setTouchpadNaturalScroll(bool enabled);
	Q_INVOKABLE bool setMouseNaturalScroll(bool enabled);
	Q_INVOKABLE bool setVirtualKeyboard(const QString& desktopPath);
	Q_INVOKABLE bool setKeyRemaps(const QVariantMap& remaps);
	Q_INVOKABLE bool addKeyRemap(const QString& fromKey, const QString& toKeysym);
	Q_INVOKABLE bool removeKeyRemap(const QString& fromKey);

signals:
	void tapToClickChanged();
	void touchpadNaturalScrollChanged();
	void mouseNaturalScrollChanged();
	void virtualKeyboardChanged();
	void virtualKeyboardsChanged();
	void keyRemapsChanged();
	void availableChanged();

private slots:
	void onDaemonChanged();
	void onServiceOwnerChanged(const QString& name, const QString& oldOwner,
		const QString& newOwner);

private:
	bool queryDaemon();
	void queryVirtualKeyboards();
	void queryKeyRemaps();
	void setAvailable(bool available);

	QDBusInterface* iface_{nullptr};
	bool tapToClick_{true};
	bool touchpadNaturalScroll_{false};
	bool mouseNaturalScroll_{false};
	QString virtualKeyboard_;
	QVariantList virtualKeyboards_;
	QVariantMap keyRemaps_;
	bool available_{false};
};

} // namespace pane::settings
