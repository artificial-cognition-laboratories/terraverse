// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"
#include "src/engine/platform/threading/turns.h"
#include <thread>
#include <vector>

TEST_CASE("turns: the server steps by just what it's given, once a step, in order")
{
	Turns turns;
	CHECK_FALSE(turns.held());
	CHECK_FALSE(turns.step(0.1f).has_value()); // (not held: nobody'd take it)

	turns.hold();
	std::vector<float> stepped;
	std::thread server([&] {
		while (turns.held())
			if (const std::optional<float> dt = turns.next()) {
				stepped.push_back(*dt);
				turns.done();
			}
	});
	CHECK(turns.step(0.5f) == 1u);
	CHECK(turns.step(0) == 2u);
	CHECK(turns.step(0.25f) == 3u);
	turns.release();
	server.join();
	CHECK(stepped == std::vector<float>{ 0.5f, 0, 0.25f });
}

TEST_CASE("turns: a step nobody takes is said, not waited on for ever")
{
	Turns turns;
	turns.hold();
	CHECK_FALSE(turns.step(0.1f, 20).has_value());
}
