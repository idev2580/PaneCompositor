// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QVariantMap>

class QDBusInterface;

namespace pane::daemon {

// Blocking client for org.pane.Compositor.Inputs on the session bus.
// All calls run on the caller's thread; the compositor answers from its
// own main loop, so calls return quickly under normal conditions.
class InputClient : public QObject {
	Q_OBJECT

public:
	explicit InputClient(QObject* parent = nullptr);

	void subscribe();

	bool tapToClick(bool* ok = nullptr);
	bool touchpadNaturalScroll(bool* ok = nullptr);
	bool mouseNaturalScroll(bool* ok = nullptr);
	bool setTapToClick(bool enabled);
	bool setTouchpadNaturalScroll(bool enabled);
	bool setMouseNaturalScroll(bool enabled);
	QString virtualKeyboard(bool* ok = nullptr);
	bool setVirtualKeyboard(const QString& desktopPath);
	QString oskMode(bool* ok = nullptr);
	bool setOskMode(const QString& mode);
	bool hasPhysicalKeyboard(bool* ok = nullptr);
	QVariantMap keyRemaps(bool* ok = nullptr);
	bool setKeyRemaps(const QVariantMap& remaps);

signals:
	void tapToClickChanged();
	void touchpadNaturalScrollChanged();
	void mouseNaturalScrollChanged();
	void virtualKeyboardChanged();
	void oskModeChanged();
	void hasPhysicalKeyboardChanged(bool present);
	void keyRemapsChanged();
	void mediaKeyPressed(const QString& action);

private:
	QDBusInterface* iface_{nullptr};
};

} // namespace pane::daemon
