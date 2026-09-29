#include "pane/shell/TopBar.hpp"

#include "pane/shell/Builder.hpp"
#include "pane/shell/ClockWidget.hpp"

#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gtkmm/application.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>

#include <utility>

namespace pane::shell {

TopBar::TopBar(const Glib::RefPtr<Gtk::Application>& application,
		std::function<void()> toggleLauncher,
		std::function<void()> toggleControlPanel)
	: builder_{Gtk::Builder::create_from_resource(
		  "/org/pane/shell/ui/top-bar.ui")},
	  clock_{std::make_unique<ClockWidget>()} {
	window_ = &requireWidget<Gtk::ApplicationWindow>(builder_, "top_bar");
	launcherButton_ = &requireWidget<Gtk::Button>(builder_, "launcher_button");
	controlButton_ = &requireWidget<Gtk::Button>(builder_, "control_button");
	clockSlot_ = &requireWidget<Gtk::Box>(builder_, "clock_slot");
	clockSlot_->append(clock_->widget());

	window_->set_application(application);
	// ---- Layer-shell declarations (BEGIN) ----
	// Blueprint cannot express layer-shell roles; the TopBar's screen-edge
	// placement is declared here and intentionally kept out of the .blp file.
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
	// ---- Layer-shell declarations (END) ----

	launcherButton_->signal_clicked().connect(std::move(toggleLauncher));
	controlButton_->signal_clicked().connect(std::move(toggleControlPanel));
}

TopBar::~TopBar() {
	if (window_) {
		window_->set_visible(false);
		window_->unset_application();
		delete window_;
		window_ = nullptr;
	}
}

void TopBar::show() { window_->present(); }

} // namespace pane::shell
