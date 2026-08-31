#include "pane/shell/LauncherPanel.hpp"

#include "pane/shell/Builder.hpp"

#include <giomm/file.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gtkmm/application.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/searchentry.h>

#include <algorithm>
#include <utility>

namespace pane::shell {

LauncherPanel::LauncherPanel(
		const Glib::RefPtr<Gtk::Application>& application)
	: builder_{Gtk::Builder::create_from_resource(
		  "/org/pane/shell/ui/launcher-panel.ui")} {
	window_ = &requireWidget<Gtk::ApplicationWindow>(builder_, "launcher_panel");
	search_ = &requireWidget<Gtk::SearchEntry>(builder_, "launcher_search");
	list_ = &requireWidget<Gtk::ListBox>(builder_, "launcher_list");
	closeButton_ = &requireWidget<Gtk::Button>(builder_,
		"launcher_close_button");

	window_->set_application(application);
	gtk_layer_init_for_window(GTK_WINDOW(window_->gobj()));
	gtk_layer_set_namespace(GTK_WINDOW(window_->gobj()), "pane-launcher-panel");
	gtk_layer_set_layer(GTK_WINDOW(window_->gobj()),
		GTK_LAYER_SHELL_LAYER_OVERLAY);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_TOP,
		true);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_BOTTOM,
		true);
	gtk_layer_set_anchor(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_LEFT,
		true);
	gtk_layer_set_margin(GTK_WINDOW(window_->gobj()), GTK_LAYER_SHELL_EDGE_TOP,
		44);
	gtk_layer_set_exclusive_zone(GTK_WINDOW(window_->gobj()), 0);
	gtk_layer_set_keyboard_mode(GTK_WINDOW(window_->gobj()),
		GTK_LAYER_SHELL_KEYBOARD_MODE_ON_DEMAND);

	closeButton_->signal_clicked().connect(
		sigc::mem_fun(*this, &LauncherPanel::hide));
	search_->signal_search_changed().connect(
		sigc::mem_fun(*this, &LauncherPanel::filterApplications));
	populateApplications();
}

LauncherPanel::~LauncherPanel() {
	if (window_) {
		window_->set_visible(false);
		window_->unset_application();
		delete window_;
		window_ = nullptr;
	}
}

void LauncherPanel::toggle() { visible() ? hide() : show(); }

void LauncherPanel::show() {
	window_->present();
	search_->grab_focus();
}

void LauncherPanel::hide() { window_->set_visible(false); }

bool LauncherPanel::visible() const noexcept {
	return window_ && window_->get_visible();
}

void LauncherPanel::populateApplications() {
	auto applications = Gio::AppInfo::get_all();
	std::sort(applications.begin(), applications.end(),
		[](const auto& left, const auto& right) {
			return Glib::ustring{left->get_display_name()}.casefold() <
				Glib::ustring{right->get_display_name()}.casefold();
		});

	for (const auto& application : applications) {
		if (!application->should_show()) {
			continue;
		}
		auto* button = Gtk::make_managed<Gtk::Button>();
		button->add_css_class("flat");
		button->set_hexpand(true);
		button->set_halign(Gtk::Align::FILL);

		auto* content = Gtk::make_managed<Gtk::Box>(
			Gtk::Orientation::HORIZONTAL, 12);
		if (auto icon = application->get_icon()) {
			auto* image = Gtk::make_managed<Gtk::Image>(icon);
			image->set_pixel_size(24);
			content->append(*image);
		}
		auto* label = Gtk::make_managed<Gtk::Label>(
			application->get_display_name());
		label->set_xalign(0.0F);
		label->set_hexpand(true);
		content->append(*label);
		button->set_child(*content);
		button->signal_clicked().connect(
			[this, application] { launch(application); });
		list_->append(*button);
		entries_.push_back({application, button,
			Glib::ustring{application->get_display_name()}.casefold()});
	}
}

void LauncherPanel::filterApplications() {
	const Glib::ustring query = search_->get_text().casefold();
	for (const auto& entry : entries_) {
		entry.button->set_visible(query.empty() ||
			entry.searchableName.find(query) != Glib::ustring::npos);
	}
}

void LauncherPanel::launch(
		const Glib::RefPtr<Gio::AppInfo>& application) {
	try {
		application->launch(std::vector<Glib::RefPtr<Gio::File>>{});
		hide();
	} catch (const Glib::Error& error) {
		g_warning("Failed to launch %s: %s",
			application->get_display_name().c_str(), error.what());
	}
}

} // namespace pane::shell
