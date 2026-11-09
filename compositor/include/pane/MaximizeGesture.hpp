#pragma once

namespace pane {

// A drag can maximize only while the window touches the work-area top
// and the pointer touches the TopBar (or the top edge without a panel).
class MaximizeGesture final {
public:
	void update(bool windowAtBoundary, bool pointerAtBoundary) noexcept;
	void reset() noexcept;
	[[nodiscard]] bool armed() const noexcept { return armed_; }

private:
	bool armed_{};
};

} // namespace pane
