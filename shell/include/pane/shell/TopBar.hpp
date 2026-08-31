#pragma once

#include <glibmm/refptr.h>
#include <sigc++/connection.h>

#include <functional>

namespace Gtk {
class Application;
class ApplicationWindow;
class Builder;
class Button;
class Label;
}

namespace pane::shell {

class TopBar final {
public:
	TopBar(const Glib::RefPtr<Gtk::Application>& application,
		std::function<void()> toggleLauncher,
		std::function<void()> toggleControlPanel);
	~TopBar();

	TopBar(const TopBar&) = delete;
	TopBar& operator=(const TopBar&) = delete;

	void show();

private:
	bool updateClock();

	Glib::RefPtr<Gtk::Builder> builder_;
	Gtk::ApplicationWindow* window_{};
	Gtk::Button* launcherButton_{};
	Gtk::Button* controlButton_{};
	Gtk::Label* clockLabel_{};
	sigc::connection clockConnection_;
};

} // namespace pane::shell
