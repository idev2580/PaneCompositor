// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "pane/TouchMapping.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
	if (!condition) {
		std::cerr << message << '\n';
		std::exit(EXIT_FAILURE);
	}
}
}

int main() {
	const std::vector<std::string> oneTouch{"touch:ELAN|04f3:2a5c|s1|p1"};
	const std::vector<std::string> twoTouches{
		"touch:ELAN|04f3:2a5c|s1|p1", "touch:Wacom|056a:52a5|s2|p2"};
	const std::vector<std::string> oneOutput{"DSI-1"};
	const std::vector<std::string> twoOutputs{"DSI-1", "DP-1"};

	const pane::TouchMap single =
		pane::resolveTouchAuto(oneTouch, oneOutput);
	require(single.size() == 1, "One touch and one output must pair");
	require(single.at("DSI-1") == oneTouch,
		"The single touchscreen must map to the single output");

	require(pane::resolveTouchAuto(oneTouch, twoOutputs).empty(),
		"One touch with several outputs must stay unassigned");
	require(pane::resolveTouchAuto(twoTouches, oneOutput).empty(),
		"Several touches with one output must stay unassigned");
	require(pane::resolveTouchAuto({}, oneOutput).empty(),
		"No touchscreen must assign nothing");
	require(pane::resolveTouchAuto(oneTouch, {}).empty(),
		"No output must assign nothing");

	const pane::TouchMap manual{{"DP-1", {"touch:Wacom|056a:52a5|s2|p2"}}};
	const pane::TouchMap effective = pane::resolveTouchEffective(
		manual, twoTouches, twoOutputs);
	require(effective.at("DP-1") == std::vector<std::string>{"touch:Wacom|056a:52a5|s2|p2"},
		"A manual assignment must win over the automatic rule");
	require(effective.find("DSI-1") == effective.end(),
		"Manual assignments must not leak onto other outputs");

	const pane::TouchMap staleTouch{{"DSI-1", {"touch:Gone|0000:0000||"}}};
	const pane::TouchMap dropped = pane::resolveTouchEffective(
		staleTouch, oneTouch, oneOutput);
	require(dropped.at("DSI-1").empty(),
		"A manual assignment to an absent device must apply nothing");
	require(dropped.find("DSI-1") != dropped.end(),
		"Manual mode must still shadow the automatic rule while shadowing");

	const pane::TouchMap staleOutput{{"GONE-1", {"touch:ELAN|04f3:2a5c|s1|p1"}}};
	require(pane::resolveTouchEffective(staleOutput, oneTouch, oneOutput) ==
			single,
		"A manual assignment to an absent output must be ignored");

	const auto found = pane::touchMapOutputFor(effective, "touch:Wacom|056a:52a5|s2|p2");
	require(found && *found == "DP-1",
		"Reverse lookup must find the assigned output");
	require(!pane::touchMapOutputFor(effective, "touch:ELAN|04f3:2a5c|s1|p1"),
		"Reverse lookup must miss unassigned devices");
	std::cout << "Touch mapping checks passed\n";
	return EXIT_SUCCESS;
}
