// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>

class QQmlApplicationEngine;
class QQuickWindow;

namespace pane::portal {

class ColorSchemeClient;
class ConsentDialogController;

// Hosts ConsentDialog.qml as a full-screen LayerShellQt overlay surface shown
// only while a portal consent prompt is active (same pattern as
// pane-polkit-agent's AuthenticationWindow).
class ConsentWindow final : public QObject {
	Q_OBJECT

public:
	ConsentWindow(QQmlApplicationEngine& engine,
		ConsentDialogController& controller, ColorSchemeClient& colors,
		QObject* parent = nullptr);

	bool load();

private:
	void configureLayer();
	void sync();

	QQmlApplicationEngine& engine_;
	ConsentDialogController& controller_;
	ColorSchemeClient& colors_;
	QQuickWindow* window_{};
};

} // namespace pane::portal
