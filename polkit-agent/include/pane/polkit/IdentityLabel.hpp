// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QString>
namespace PolkitQt1 {
class Identity;
}
namespace pane::polkit {
// Text shown for an identity in the dialog. polkit writes a user as
// "unix-user:<login>" (or "unix-user:<uid>" without a passwd entry); such
// users are shown as "Full Name (login)" when a full name exists, else
// as the login. Anything else ("unix-group:wheel") is shown as is.
QString identityLabel(const PolkitQt1::Identity& identity);
QString identityLabel(const QString& polkitString);
}
