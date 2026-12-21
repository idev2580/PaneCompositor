// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/SnapGesture.hpp"

namespace pane {

void SnapGesture::update(SnapTarget zone) noexcept {
	if (recordIgnoredZone_) {
		ignoredZone_ = zone;
		recordIgnoredZone_ = false;
	}
	// Once the drag is outside the ignored zone, that zone counts again.
	if (zone != ignoredZone_) ignoredZone_ = SnapTarget::None;
	target_ = zone == ignoredZone_ ? SnapTarget::None : zone;
}

void SnapGesture::disarm() noexcept {
	target_ = SnapTarget::None;
}

void SnapGesture::ignoreStartZone() noexcept {
	target_ = SnapTarget::None;
	recordIgnoredZone_ = true;
}

void SnapGesture::reset() noexcept {
	target_ = SnapTarget::None;
	ignoredZone_ = SnapTarget::None;
	recordIgnoredZone_ = false;
}

} // namespace pane
