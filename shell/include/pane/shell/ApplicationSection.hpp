// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QString>
namespace pane::shell {
// Bucket a localized display name into a contiguous launcher section.
QString applicationSection(const QString& name);
}
