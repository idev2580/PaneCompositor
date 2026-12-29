// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QList>
#include <QObject>
#include <QVariantMap>

namespace pane::daemon {

class InputClient;
class SettingsStore;

// Session-bus policy endpoint: org.pane.Settings.Inputs at
// /org/pane/Settings/Inputs. Every change is stored first and then
// forwarded to the compositor. All settings here are global policy,
// not per-device configuration.
class InputService : public QObject {
	Q_OBJECT
	Q_CLASSINFO("D-Bus Interface", "org.pane.Settings.Inputs")

public:
	InputService(InputClient* client, SettingsStore* store,
		QObject* parent = nullptr);

public slots:
	bool GetTapToClick();
	bool GetTouchpadNaturalScroll();
	bool GetMouseNaturalScroll();
	bool SetTapToClick(bool enabled);
	bool SetTouchpadNaturalScroll(bool enabled);
	bool SetMouseNaturalScroll(bool enabled);
	QString GetVirtualKeyboard();
	bool SetVirtualKeyboard(const QString& desktopPath);
	QList<QVariantMap> ListVirtualKeyboards();
	QString GetOskMode();
	bool SetOskMode(const QString& mode);
	bool GetHasPhysicalKeyboard();
	QVariantMap GetKeyRemaps();
	bool SetKeyRemaps(const QVariantMap& remaps);

signals:
	void TapToClickChanged();
	void TouchpadNaturalScrollChanged();
	void MouseNaturalScrollChanged();
	void VirtualKeyboardChanged();
	void OskModeChanged();
	void HasPhysicalKeyboardChanged(bool present);
	void KeyRemapsChanged();

private:
	InputClient* client_;
	SettingsStore* store_;
};

} // namespace pane::daemon
