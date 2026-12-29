// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QGuiApplication>
#include <QPainter>
#include <QTextLayout>
#include <cmath>

namespace pane {
// Measure and draw the same shaped lines. Page boundaries must not split a
// grapheme, discard a wrapping space or reinterpret a title as rich text.
class HintPages {
public:
    static int lineHeight() { return qCeil(QFontMetricsF(QGuiApplication::font()).height()); }
    static int height(int lines) { return lines * lineHeight() + 8; }

    QSize layout(const QString& text, int maxWidth, int maxHeight) {
        const auto font = QGuiApplication::font();
        const int width = std::min(maxWidth, qCeil(QFontMetricsF(font).horizontalAdvance(text)) + 18);
        if (width <= 16 || maxHeight < height(1)) return {};
        original_ = text;
        layout_.setFont(font);
        layout_.setText(QString(text).replace(u'\n', QChar::LineSeparator));
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout_.setTextOption(option);
        layout_.beginLayout();
        while (true) {
            auto line = layout_.createLine();
            if (!line.isValid()) break;
            line.setLineWidth(width - 16);
        }
        layout_.endLayout();
        spacing_ = lineHeight();
        lines_ = std::min(layout_.lineCount(), (maxHeight - 8) / spacing_);
        return {width, lines_ * spacing_ + 8};
    }
    int count() const { return (layout_.lineCount() + lines_ - 1) / lines_; }
    QString page(int index) const {
        const int first = layout_.lineAt(index * lines_).textStart();
        const int end = (index + 1) * lines_;
        return original_.mid(first, end >= layout_.lineCount() ? -1 : layout_.lineAt(end).textStart() - first);
    }
    void draw(QPainter* painter, int index) const {
        for (int i = 0; i < lines_ && index * lines_ + i < layout_.lineCount(); ++i)
            layout_.lineAt(index * lines_ + i).draw(painter, QPointF(8, 4 + i * spacing_));
    }
private:
    QTextLayout layout_;
    QString original_;
    int lines_ = 1, spacing_ = 0;
};
} // namespace pane
