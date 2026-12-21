// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QObject>
#include <QString>
#include <QVariant>

namespace pane::daemon {

// Blocking client for org.pane.Compositor.Power on the session bus:
// pushes the stored power button and lid actions to the compositor.
// A false result means the compositor is absent, rejected the value, or
// stored it but could not take the logind lock the action needs.
class PowerClient : public QObject {
	Q_OBJECT

public:
	explicit PowerClient(QObject* parent = nullptr);

	bool setPowerButtonAction(const QString& action);
	bool setLidCloseAction(const QString& action);
	bool setScreenOffTimeout(uint seconds);
	bool setAutoSuspendTimeout(uint seconds);

private:
	bool call(const char* method, const QVariant& argument);
};

} // namespace pane::daemon
