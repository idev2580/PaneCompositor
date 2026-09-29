#include "pane/shell/ClockWidget.hpp"

#include "pane/shell/Builder.hpp"

#include <glibmm/datetime.h>
#include <glibmm/main.h>
#include <gtkmm/label.h>
#include <gtkmm/widget.h>

namespace pane::shell {
namespace {

// Display format for the clock label (see strftime via Glib::DateTime::format).
constexpr const char* kClockFormat = "%a %H:%M";
// Refresh period in seconds. TODO: align ticks to minute boundaries so the
// label never lags the wall clock by up to one full period.
constexpr unsigned int kClockIntervalSeconds = 30;

} // namespace

ClockWidget::ClockWidget()
	: builder_{Gtk::Builder::create_from_resource(
		  "/org/pane/shell/ui/clock-widget.ui")} {
	label_ = &requireWidget<Gtk::Label>(builder_, "clock_label");
	refresh();
	timer_ = Glib::signal_timeout().connect_seconds(
		sigc::mem_fun(*this, &ClockWidget::refresh),
		kClockIntervalSeconds);
}

ClockWidget::~ClockWidget() {
	timer_.disconnect();
}

Gtk::Widget& ClockWidget::widget() noexcept {
	return *label_;
}

bool ClockWidget::refresh() {
	const auto now = Glib::DateTime::create_now_local();
	label_->set_text(now.format(kClockFormat));
	return true;
}

} // namespace pane::shell
