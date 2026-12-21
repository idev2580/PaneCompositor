// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QByteArray>
#include <QString>

// Checks the current user's account password with PAM, as KDE's lock
// screen does (docs/design/LockScreen.md 2.2). Blocks while PAM works
// (pam_unix waits about 2 s after a wrong password): call it off the GUI
// thread.
namespace pane::lockscreen {

// The PAM service used: pane-lockscreen when its file is installed,
// otherwise KDE's "kde" service (auth include common-auth), otherwise
// "login".
[[nodiscard]] QByteArray pamServiceName();
// The name of the user running this process (getpwuid_r, safe on any
// thread). If the account database cannot be read: $USER when
// allowEnvironment (display only), otherwise empty.
[[nodiscard]] QByteArray currentUserName(bool allowEnvironment = true);
// True when `password` is the password of the user running this process.
// refreshCredentials: renew credentials such as Kerberos tickets after a
// good password (the lock screen does, the settings daemon does not).
[[nodiscard]] bool checkPassword(const QByteArray& password,
	bool refreshCredentials = false);

} // namespace pane::lockscreen
