// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QList>
#include <QVariantMap>

namespace pane::daemon {

// Order of the Wi-Fi list returned by GetNetworks. NetworkManagerQt keeps
// networks in a QHash, whose order changes whenever networks are added
// or removed, so the list is sorted here: the current network ("active")
// first, then saved ones ("known"), then the rest; SSIDs alphabetically
// (case-insensitive) inside each group. Signal strength is not used,
// because it changes all the time and would reorder the list again.
void sortNetworks(QList<QVariantMap>& networks);

} // namespace pane::daemon
