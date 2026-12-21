// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>

namespace pane::daemon {

// Client for org.pane.Compositor.Shell: tells the compositor the stored
// colour scheme ("dark" or "light") and main colour ("purple" or "blue")
// so its own drawing (the maximize preview) matches the shell
// (requirement 23). The calls do not wait for the reply: the daemon
// stays responsive on its own bus name even if the compositor is slow,
// and a failure is only logged.
class CompositorShellClient : public QObject {
	Q_OBJECT

public:
	explicit CompositorShellClient(QObject* parent = nullptr);

	void setColorScheme(const QString& scheme);
	void setMainColor(const QString& color);

private:
	void send(const QString& method, const QString& value);
};

} // namespace pane::daemon
