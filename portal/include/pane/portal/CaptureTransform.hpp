// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include <QImage>
#include <QTransform>
#include <wayland-client-protocol.h>

namespace pane::portal {

// The capture protocol describes the transform applied to the raw buffer.
// Undo it before supplying upright pixels to screenshots and PipeWire.
inline QImage orientCapture(const QImage& image, unsigned transform) {
	if (transform == WL_OUTPUT_TRANSFORM_NORMAL ||
			transform > WL_OUTPUT_TRANSFORM_FLIPPED_270) {
		return image;
	}
	QTransform matrix;
	if (transform >= WL_OUTPUT_TRANSFORM_FLIPPED) {
		matrix.scale(-1, 1);
	}
	matrix.rotate(90 * (transform % 4));
	return image.transformed(matrix);
}

} // namespace pane::portal
