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
// True when `password` is the password of the user running this process.
[[nodiscard]] bool checkPassword(const QByteArray& password);

} // namespace pane::lockscreen
