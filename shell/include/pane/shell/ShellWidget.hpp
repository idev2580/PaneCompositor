#pragma once

namespace Gtk {
class Widget;
}

namespace pane::shell {

// Long-term common interface for embeddable shell components
// (TopBar children today, side panels later).
// Input: none. Result: implementors expose their root widget for embedding.
class ShellWidget {
public:
	virtual ~ShellWidget() = default;

	// Output: the root widget owned by this component; valid while *this lives.
	virtual Gtk::Widget& widget() noexcept = 0;
};

} // namespace pane::shell
