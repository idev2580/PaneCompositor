#include "pane/SnapGesture.hpp"

namespace pane {

void SnapGesture::update(SnapTarget zone) noexcept {
	target_ = zone;
}

void SnapGesture::reset() noexcept {
	target_ = SnapTarget::None;
}

} // namespace pane
