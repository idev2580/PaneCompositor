#include "pane/shell/ShellApplication.hpp"

int main(int argc, char** argv) {
	pane::shell::ShellApplication application;
	return application.run(argc, argv);
}
