// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/shell/ApplicationSection.hpp"
#include <QStringList>
namespace pane::shell {
QString applicationSection(const QString& name) {
    const auto trimmed = name.trimmed().normalized(QString::NormalizationForm_C);
    if (trimmed.isEmpty()) return QStringLiteral("#");
    const char32_t first = trimmed.toUcs4().front();
    static const QStringList initials = {
        "ㄱ", "ㄲ", "ㄴ", "ㄷ", "ㄸ", "ㄹ", "ㅁ", "ㅂ", "ㅃ", "ㅅ",
        "ㅆ", "ㅇ", "ㅈ", "ㅉ", "ㅊ", "ㅋ", "ㅌ", "ㅍ", "ㅎ"};
    if (first >= 0xAC00 && first <= 0xD7A3)
        return initials[static_cast<qsizetype>((first - 0xAC00) / (21 * 28))];
    if (first >= 0x1100 && first <= 0x1112)
        return initials[static_cast<qsizetype>(first - 0x1100)];
    if (!QChar::isLetter(first)) return QStringLiteral("#");
    return QString::fromUcs4(&first, 1).toUpper();
}
}
