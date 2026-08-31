#pragma once

#include <glibmm/refptr.h>

namespace Gtk {
class Application;
class ApplicationWindow;
class Builder;
class Button;
}

namespace pane::shell {

class ControlPanel final {
public:
	explicit ControlPanel(const Glib::RefPtr<Gtk::Application>& application);
	~ControlPanel();

	ControlPanel(const ControlPanel&) = delete;
	ControlPanel& operator=(const ControlPanel&) = delete;

	void toggle();
	void show();
	void hide();
	[[nodiscard]] bool visible() const noexcept;

private:
	Glib::RefPtr<Gtk::Builder> builder_;
	Gtk::ApplicationWindow* window_{};
	Gtk::Button* closeButton_{};
	Gtk::Button* settingsButton_{};
};

} // namespace pane::shell
