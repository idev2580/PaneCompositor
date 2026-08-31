#include "pane/shell/ControlPanel.hpp"

#include "pane/shell/Builder.hpp"

#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gtkmm/application.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/button.h>
#include <gtkmm/scale.h>

namespace pane::shell {

ControlPanel::ControlPanel(
		const Glib::RefPtr<Gtk::Application>& application)
	: builder_{Gtk::Builder::create_from_resource(
		  "/org/pane/shell/ui/control-panel.ui")} {
	window_ = &requireWidget<Gtk::ApplicationWindow>(builder_, "control_panel");
	closeButton_ = &requireWidget<Gtk::Button>(builder_, "control_close_button");
	settingsButton_ = &requireWidget<Gtk::Button>(builder_, "settings_button");
	auto& volume = requireWidget<Gtk::Scale>(builder_, "volume_scale");
	volume.set_range(0.0, 100.0);
	volume.set_increments(1.0, 10.0);
	volume.set_value(65.0);
	auto& brightness = requireWidget<Gtk::Scale>(builder_, "brightness_scale");
	brightness.set_range(0.0, 100.0);
	brightness.set_increments(1.0, 10.0);
	brightness.set_value(80.0);

	window_->set_application(application);
	gtk_layer_init_for_window(GTK_WINDOW(window_->gobj()));
	gtk_layer_set_namespace(GTK_WINDOW(window_->gobj()), "pane-control-panel");
	gtk_layer_set_layer(GTK_WINDOW(window_->gobj()),
		GTK_LAYER_SHELL_LAYER_OVERLAY);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_TOP,
		true);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_BOTTOM,
		true);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_RIGHT,
		true);
	gtk_layer_set_margin(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_TOP,
		44);
	gtk_layer_set_exclusive_zone(GTK_WINDOW(window_->gobj()), 0);
	gtk_layer_set_keyboard_mode(GTK_WINDOW(window_->gobj()),
		GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);

	closeButton_->signal_clicked().connect(
		sigc::mem_fun(*this, &ControlPanel::hide));
	settingsButton_->set_sensitive(false);
	settingsButton_->set_tooltip_text(
		"Settings service integration is not implemented yet");
}

ControlPanel::~ControlPanel() {
	if (window_) {
		window_->set_visible(false);
		window_->unset_application();
		delete window_;
		window_ = nullptr;
	}
}

void ControlPanel::toggle() { visible() ? hide() : show(); }

void ControlPanel::show() { window_->present(); }

void ControlPanel::hide() { window_->set_visible(false); }

bool ControlPanel::visible() const noexcept {
	return window_ && window_->get_visible();
}

} // namespace pane::shell
