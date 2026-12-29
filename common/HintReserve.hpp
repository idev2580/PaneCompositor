// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <QQuickItem>
#include <QQuickWindow>
#include <algorithm>
#include <cmath>

namespace pane {
inline QRectF clippedRect(QQuickItem* item) {
    if (!item || !item->window() || !item->isVisible()) return {};
    QRectF rect = item->mapRectToScene(item->boundingRect());
    for (auto* ancestor = item; ancestor; ancestor = ancestor->parentItem()) {
        if (ancestor->opacity() <= 0) return {};
        if (ancestor->clip())
            rect &= ancestor->mapRectToScene(ancestor->clipRect());
    }
    return rect & item->window()->contentItem()->boundingRect();
}

struct HintPlacement {
    QString host;
    QRectF rect;
};

// Centred shell panels start at the bar and grow towards the opposite edge.
// The remaining full-width strip can host even a screen-wide wrapped title.
inline QRectF beyondPanels(QRectF output, QRectF bar, const QList<QRectF>& obstacles, bool top) {
    qreal edge = top ? bar.bottom() : bar.top();
    for (const auto& obstacle : obstacles) {
        if (!obstacle.intersects(output)) continue;
        edge = top ? std::max(edge, obstacle.bottom()) : std::min(edge, obstacle.top());
    }
    if (top) output.setTop(std::ceil(edge) + 4);
    else output.setBottom(std::floor(edge) - 4);
    return output;
}

inline HintPlacement placeHint(QRectF output, QRectF content, QRectF reserved, QRectF source,
                               const QList<QRectF>& obstacles, QSizeF size, QRectF bar = {}, bool top = true) {
    if (size.isEmpty()) return {};
    const auto clear = [&](QRectF rect) {
        return output.contains(rect) && !rect.intersects(source) &&
            std::none_of(obstacles.begin(), obstacles.end(), [rect](QRectF r) { return r.intersects(rect); });
    };
    constexpr int gap = 4;
    const auto w = size.width(), h = size.height();
    const auto x = std::round(source.center().x() - w / 2);
    const auto y = std::round(source.center().y() - h / 2);
    if (!bar.isEmpty()) {
        // Layer-shell positions are relative to the output, not global desktop coordinates.
        const auto leftEdge = std::clamp(x, output.left(), std::max(output.left(), output.right() - w));
        QRectF rect{leftEdge,
                    top ? bar.bottom() + gap : bar.top() - gap - h, w, h};
        if (clear(rect)) return {QStringLiteral("bar"), rect};
        // An open, centred panel can leave a usable strip on either side.
        // Choose the nearest free strip and break ties towards the left.
        QRectF best;
        for (const auto& obstacle : obstacles) {
            for (qreal left : {std::floor(obstacle.left() - w), std::ceil(obstacle.right())}) {
                rect.moveLeft(left);
                if (clear(rect) && (best.isEmpty() || std::abs(x - left) < std::abs(x - best.left())
                    || (std::abs(x - left) == std::abs(x - best.left()) && left < best.left())))
                    best = rect;
            }
        }
        if (!best.isEmpty()) return {QStringLiteral("bar"), best};
        const auto free = beyondPanels(output, bar, obstacles, top);
        rect.moveTo(leftEdge, top ? free.top() : free.bottom() - h);
        if (free.height() >= h && clear(rect)) return {QStringLiteral("bar"), rect};
    } else if (w <= content.width() && h <= content.height()) {
        const auto cx = std::clamp(x, content.left(), content.right() - w);
        const auto cy = std::clamp(y, content.top(), content.bottom() - h);
        for (QRectF rect : {QRectF{cx, std::floor(source.top()) - gap - h, w, h},
                            QRectF{cx, std::ceil(source.bottom()) + gap, w, h},
                            QRectF{std::ceil(source.right()) + gap, cy, w, h},
                            QRectF{std::floor(source.left()) - gap - w, cy, w, h}}) {
            if (content.contains(rect) && clear(rect)) return {QStringLiteral("content"), rect};
        }
    }
    if (!reserved.isEmpty() && clear(reserved)) return {QStringLiteral("reserved"), reserved};
    return {};
}
} // namespace pane
