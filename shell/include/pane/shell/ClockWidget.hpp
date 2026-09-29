#pragma once

#include "pane/shell/ShellWidget.hpp"

#include <glibmm/refptr.h>
#include <sigc++/connection.h>

namespace Gtk {
class Builder;
class Label;
class Widget;
}

namespace pane::shell {

// ClockWidget: self-contained clock component implementing ShellWidget.
// Owns its label (declared in clock-widget.blp) and its refresh timeout.
// Input: none (constructs its own Builder/resources).
// Result: widget() returns the label to embed; it refreshes itself.
class ClockWidget final : public ShellWidget {
public:
	ClockWidget();
	~ClockWidget() override;

	ClockWidget(const ClockWidget&) = delete;
	ClockWidget& operator=(const ClockWidget&) = delete;

	Gtk::Widget& widget() noexcept override;

private:
	// Output: true to keep the timeout alive. Result: label shows local time.
	bool refresh();

	Glib::RefPtr<Gtk::Builder> builder_;
	Gtk::Label* label_{};
	sigc::connection timer_;
};

} // namespace pane::shell
