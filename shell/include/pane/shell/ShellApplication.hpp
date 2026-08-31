#pragma once

#include <gtkmm/application.h>
#include <gtkmm/cssprovider.h>

#include <memory>

namespace pane::shell {

class ControlPanel;
class LauncherPanel;
class TopBar;

class ShellApplication final {
public:
	ShellApplication();
	~ShellApplication();

	ShellApplication(const ShellApplication&) = delete;
	ShellApplication& operator=(const ShellApplication&) = delete;

	int run(int argc, char** argv);

private:
	void activate();
	void shutdown();
	void loadStyle();
	void toggleLauncher();
	void toggleControlPanel();

	Glib::RefPtr<Gtk::Application> application_;
	Glib::RefPtr<Gtk::CssProvider> styleProvider_;
	std::unique_ptr<TopBar> topBar_;
	std::unique_ptr<LauncherPanel> launcherPanel_;
	std::unique_ptr<ControlPanel> controlPanel_;
};

} // namespace pane::shell
