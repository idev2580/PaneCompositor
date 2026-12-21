// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/polkit/IdentityLabel.hpp"
#include <PolkitQt1/Identity>
#include <pwd.h>
namespace pane::polkit {
namespace {
const passwd* findUser(const QString& value) {
    bool numeric = false;
    const uint uid = value.toUInt(&numeric);
    return numeric ? ::getpwuid(static_cast<uid_t>(uid)) : ::getpwnam(value.toLocal8Bit().constData());
}
}
QString identityLabel(const PolkitQt1::Identity& identity) {
    return identityLabel(identity.toString());
}
QString identityLabel(const QString& polkitString) {
    const QString prefix = QStringLiteral("unix-user:");
    if (!polkitString.startsWith(prefix)) return polkitString;
    const QString value = polkitString.mid(prefix.size());
    const passwd* entry = findUser(value);
    if (!entry || !entry->pw_name) return value;
    const QString login = QString::fromLocal8Bit(entry->pw_name);
    // pw_gecos is "Full Name,room,phone,..."; only the first field is the name.
    const QString fullName = entry->pw_gecos
        ? QString::fromLocal8Bit(entry->pw_gecos).section(QLatin1Char(','), 0, 0).trimmed()
        : QString{};
    if (fullName.isEmpty() || fullName == login) return login;
    return QStringLiteral("%1 (%2)").arg(fullName, login);
}
}
