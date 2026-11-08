#pragma once
#include <QString>
namespace pane::shell {
// Bucket a localized display name into a contiguous launcher section.
QString applicationSection(const QString& name);
}
