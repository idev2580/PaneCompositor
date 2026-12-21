// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TestInput.hpp"

#include "pane/Wlroots.hpp"

#include <cstdlib>
#include <cstring>

namespace pane {

std::unique_ptr<TestInput> TestInput::create(Server& server) {
	static_cast<void>(server);
	const char* flag = std::getenv("PANE_TEST_INPUT");
	if (!flag || std::strcmp(flag, "1") != 0) {
		return nullptr;
	}
	wlr_log(WLR_INFO,
		"PANE_TEST_INPUT=1: keeping pointer and keyboard seat capabilities active");
	return std::unique_ptr<TestInput>{new TestInput{}};
}

} // namespace pane
