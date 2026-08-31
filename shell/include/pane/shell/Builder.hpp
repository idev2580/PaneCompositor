#pragma once

#include <gtkmm/builder.h>

#include <stdexcept>
#include <string>

namespace pane::shell {

template <typename Widget>
Widget& requireWidget(const Glib::RefPtr<Gtk::Builder>& builder,
		const char* identifier) {
	if (auto* widget = builder->get_widget<Widget>(identifier)) {
		return *widget;
	}
	throw std::runtime_error{std::string{"Missing widget in UI resource: "} +
		identifier};
}

} // namespace pane::shell
