// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once

#include "pane/XwaylandTitleBar.hpp"
#include "../../../common/ButtonPress.hpp"

#include <algorithm>
#include <vector>

namespace pane {

class Touch;
class XwaylandView;

// One per seat. A second finger may land on another device, on a client,
// or on empty space; none of those contacts should be redirected here.
class TitlebarInput final {
public:
	using Part = XwaylandTitleBar::Part;
	struct Contact {
		const Touch* device;
		std::int32_t id;
		bool operator==(const Contact&) const = default;
	};

	void down(Contact contact) {
		if (!contacts_.empty()) cancel();
		if (std::find(contacts_.begin(), contacts_.end(), contact) == contacts_.end())
			contacts_.push_back(contact);
	}
	void end(Contact contact) noexcept {
		if (std::erase(contacts_, contact)) cancel();
	}
	void forgetDevice(const Touch* device) noexcept {
		if (std::erase_if(contacts_, [device](Contact c) { return c.device == device; }))
			cancel();
	}
	void forgetView(const XwaylandView* view) noexcept {
		if (view == view_) cancel();
	}

	void press(Contact c, const XwaylandView* view, Part part,
			double x, double y, std::uint32_t timeMs) noexcept {
		if (!sole(c) || !view || part == Part::None || part == Part::Drag) return;
		view_ = view;
		part_ = part;
		press_.start(c.id, x, y, timeMs, true);
	}
	void move(Contact c, const XwaylandView* view, Part part, double x, double y) noexcept {
		if (!press_.move(c.id, x, y, matches(c, view, part))) cancel();
	}
	// Right click has no title bar button action. No timer is needed:
	// release checks elapsed time even if there were no motion events.
	[[nodiscard]] bool release(Contact c, const XwaylandView* view, Part part,
			double x, double y, std::uint32_t timeMs) noexcept {
		const auto result = press_.release(c.id, x, y, timeMs, matches(c, view, part));
		cancel();
		return result == ButtonPress::Result::Left;
	}

private:
	bool sole(Contact c) const noexcept {
		return contacts_.size() == 1 && contacts_.front() == c;
	}
	bool matches(Contact c, const XwaylandView* view, Part part) const noexcept {
		return sole(c) && view && view == view_ && part == part_;
	}
	void cancel() noexcept {
		press_.cancel();
		view_ = nullptr;
	}

	std::vector<Contact> contacts_;
	const XwaylandView* view_{};
	Part part_{Part::None};
	ButtonPress press_;
};

} // namespace pane
