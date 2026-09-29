#pragma once

#include <glibmm/refptr.h>

#include <functional>
#include <memory>

namespace Gtk {
class Application;
class ApplicationWindow;
class Box;
class Builder;
class Button;
}

namespace pane::shell {

class ClockWidget;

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
	Glib::RefPtr<Gtk::Builder> builder_;
	Gtk::ApplicationWindow* window_{};
	Gtk::Button* launcherButton_{};
	Gtk::Button* controlButton_{};
	Gtk::Box* clockSlot_{};
	std::unique_ptr<ClockWidget> clock_;
};

} // namespace pane::shell
