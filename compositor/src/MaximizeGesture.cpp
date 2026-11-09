#include "pane/MaximizeGesture.hpp"

namespace pane {

void MaximizeGesture::update(bool windowAtBoundary, bool pointerAtBoundary) noexcept {
	armed_ = windowAtBoundary && pointerAtBoundary;
}

void MaximizeGesture::reset() noexcept {
	armed_ = false;
}

} // namespace pane
