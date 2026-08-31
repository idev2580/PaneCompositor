#include "pane/shell/TopBar.hpp"

#include "pane/shell/Builder.hpp"

#include <glibmm/datetime.h>
#include <glibmm/main.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gtkmm/application.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>

#include <utility>

namespace pane::shell {

TopBar::TopBar(const Glib::RefPtr<Gtk::Application>& application,
		std::function<void()> toggleLauncher,
		std::function<void()> toggleControlPanel)
	: builder_{Gtk::Builder::create_from_resource(
		  "/org/pane/shell/ui/top-bar.ui")} {
	window_ = &requireWidget<Gtk::ApplicationWindow>(builder_, "top_bar");
	launcherButton_ = &requireWidget<Gtk::Button>(builder_, "launcher_button");
	controlButton_ = &requireWidget<Gtk::Button>(builder_, "control_button");
	clockLabel_ = &requireWidget<Gtk::Label>(builder_, "clock_label");

	window_->set_application(application);
	gtk_layer_init_for_window(GTK_WINDOW(window_->gobj()));
	gtk_layer_set_namespace(GTK_WINDOW(window_->gobj()), "pane-top-bar");
	gtk_layer_set_layer(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_LAYER_TOP);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_TOP,
		true);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_LEFT,
		true);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_RIGHT,
		true);
	gtk_layer_auto_exclusive_zone_enable(GTK_WINDOW(window_->gobj()));
	gtk_layer_set_keyboard_mode(GTK_WINDOW(window_->gobj()),
		GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);

	launcherButton_->signal_clicked().connect(std::move(toggleLauncher));
	controlButton_->signal_clicked().connect(std::move(toggleControlPanel));
	updateClock();
	clockConnection_ = Glib::signal_timeout().connect_seconds(
		sigc::mem_fun(*this, &TopBar::updateClock), 30);
}

TopBar::~TopBar() {
	clockConnection_.disconnect();
	if (window_) {
		window_->set_visible(false);
		window_->unset_application();
		delete window_;
		window_ = nullptr;
	}
}

void TopBar::show() { window_->present(); }

bool TopBar::updateClock() {
	const auto now = Glib::DateTime::create_now_local();
	clockLabel_->set_text(now.format("%a %H:%M"));
	return true;
}

} // namespace pane::shell
