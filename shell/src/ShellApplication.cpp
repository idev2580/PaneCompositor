#include "pane/shell/ShellApplication.hpp"

#include "pane/shell/ControlPanel.hpp"
#include "pane/shell/LauncherPanel.hpp"
#include "pane/shell/TopBar.hpp"

#include <gdkmm/display.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gtkmm/styleprovider.h>

#include <exception>
#include <stdexcept>

namespace pane::shell {

ShellApplication::ShellApplication()
	: application_{Gtk::Application::create("org.pane.shell",
		  Gio::Application::Flags::NON_UNIQUE)} {
	application_->signal_activate().connect(
		sigc::mem_fun(*this, &ShellApplication::activate));
	application_->signal_shutdown().connect(
		sigc::mem_fun(*this, &ShellApplication::shutdown));
}

ShellApplication::~ShellApplication() { shutdown(); }

int ShellApplication::run(int argc, char** argv) {
	return application_->run(argc, argv);
}

void ShellApplication::activate() {
	if (topBar_) {
		topBar_->show();
		return;
	}

	try {
		if (!gtk_layer_is_supported()) {
			throw std::runtime_error{
				"The active Wayland compositor does not support layer-shell"};
		}
		loadStyle();
		launcherPanel_ = std::make_unique<LauncherPanel>(application_);
		controlPanel_ = std::make_unique<ControlPanel>(application_);
		topBar_ = std::make_unique<TopBar>(application_,
			[this] { toggleLauncher(); },
			[this] { toggleControlPanel(); });
		topBar_->show();
	} catch (const std::exception& error) {
		g_warning("Failed to initialize Pane Shell: %s", error.what());
		application_->quit();
	}
}

void ShellApplication::shutdown() {
	topBar_.reset();
	launcherPanel_.reset();
	controlPanel_.reset();
	styleProvider_.reset();
}

void ShellApplication::loadStyle() {
	auto display = Gdk::Display::get_default();
	if (!display) {
		throw std::runtime_error{"No GDK display is available"};
	}
	styleProvider_ = Gtk::CssProvider::create();
	styleProvider_->load_from_resource("/org/pane/shell/style.css");
	Gtk::StyleProvider::add_provider_for_display(display, styleProvider_,
		GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

void ShellApplication::toggleLauncher() {
	if (controlPanel_->visible()) {
		controlPanel_->hide();
	}
	launcherPanel_->toggle();
}

void ShellApplication::toggleControlPanel() {
	if (launcherPanel_->visible()) {
		launcherPanel_->hide();
	}
	controlPanel_->toggle();
}

} // namespace pane::shell
