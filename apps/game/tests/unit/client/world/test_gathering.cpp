// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// F held gathers what lies round the feet: not on a press, then once a hold, then each EVERY while it's held.
#include "tests/unit/unit.h"
#include "src/client/world/player/gathering.h"

TEST_CASE("a press of F never gathers; held, it asks at once and then every quarter second")
{
	Gathering g;
	CHECK_FALSE(g.step(0.1f, true));
	CHECK_FALSE(g.step(0.1f, false)); // let go: a press, the one item looked at taken
	CHECK_FALSE(g.step(0.2f, true));
	CHECK(g.step(0.15f, true));       // past HOLD
	CHECK_FALSE(g.step(0.1f, true));
	CHECK_FALSE(g.step(0.1f, true));
	CHECK(g.step(0.1f, true));        // EVERY since
	CHECK_FALSE(g.step(0.01f, false));
	CHECK_FALSE(g.step(0.2f, true));  // a new hold starts again from nothing
	CHECK(g.step(0.2f, true));
}
