#pragma once

#include <giomm/appinfo.h>
#include <glibmm/refptr.h>

#include <vector>

namespace Gtk {
class Application;
class ApplicationWindow;
class Builder;
class Button;
class ListBox;
class SearchEntry;
}

namespace pane::shell {

class LauncherPanel final {
public:
	explicit LauncherPanel(const Glib::RefPtr<Gtk::Application>& application);
	~LauncherPanel();

	LauncherPanel(const LauncherPanel&) = delete;
	LauncherPanel& operator=(const LauncherPanel&) = delete;

	void toggle();
	void show();
	void hide();
	[[nodiscard]] bool visible() const noexcept;

private:
	struct ApplicationEntry {
		Glib::RefPtr<Gio::AppInfo> application;
		Gtk::Button* button{};
		Glib::ustring searchableName;
	};

	void populateApplications();
	void filterApplications();
	void launch(const Glib::RefPtr<Gio::AppInfo>& application);

	Glib::RefPtr<Gtk::Builder> builder_;
	Gtk::ApplicationWindow* window_{};
	Gtk::SearchEntry* search_{};
	Gtk::ListBox* list_{};
	Gtk::Button* closeButton_{};
	std::vector<ApplicationEntry> entries_;
};

} // namespace pane::shell
