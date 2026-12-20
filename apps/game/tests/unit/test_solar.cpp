// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/views/game/sky/sky.h"
#include "src/client/views/game/sky/solar.h"
#include "src/engine/runtime/state/map/light/daynightratio.h"

namespace {

bool near(float a, float b, float tolerance);
u32 light(const SkySolar &s, float time_of_day);

} // namespace

TEST_CASE("Solar: the sun's elevation by place and time")
{
	CHECK(near(solar::elevation({ true, 0, 0 }, 0.5f), 90, 0.1f));
	CHECK(near(solar::elevation({ true, 60, 23 }, 0.5f), 53, 0.1f));
	CHECK(near(solar::elevation({ true, 0, 0 }, 0.25f), 0, 0.1f));
	CHECK(solar::elevation({ true, 80, -23 }, 0.5f) < 0);  // polar night
	CHECK(solar::elevation({ true, 80, 23 }, 0.0f) > 0);   // midnight sun
}

TEST_CASE("Solar: the wicked time of day inverts")
{
	for (float t = 0.0f; t < 1.0f; t += 0.01f)
		CHECK(near(getTimeOfDayFromWicked(getWickedTimeOfDay(t)), t, 1e-4f));
}

TEST_CASE("Solar: light follows the sun's height")
{
	SkySolar equator{ true, 0, 0 }, polar_winter{ true, 80, -23 }, polar_summer{ true, 80, 23 };
	CHECK((u32)light(equator, 0.5f) == (u32)1000u);       // full day at noon
	CHECK(light(equator, 0.0f) < 300);                // night at midnight
	CHECK(light(polar_winter, 0.5f) < 1000);          // the sun never rises
	SkySolar arctic_winter{ true, 70, -23 };            // noon sun 3° below the horizon
	CHECK(light(arctic_winter, 0.5f) > light(arctic_winter, 0.0f)); // a twilight noon
	CHECK(light(polar_summer, 0.0f) > 900);           // midnight sun, 3° up: dawn-bright
	// the same sun height gives the same light on either side of noon
	CHECK((u32)light(equator, 0.3f) == (u32)light(equator, 0.7f));
}

// A 30-hour day: the clock runs on through the engine's midnight, and one date
// and time always read the same, however often they're asked or set.
TEST_CASE("Solar: a 30-hour day reads the same however often it is asked")
{
	SkySolar s{ true, 40, 10 };
	s.turns = 0.8f;
	s.at = 0.1f;
	CHECK(near(solar::localTime(s, 7, 0.9999f), solar::localTime(s, 8, 0), 0.001f));
	const float light = solar::apparentTime(s, 12, 0.5f);
	for (int i = 0; i < 5; i++)
		CHECK(solar::apparentTime(s, 12, 0.5f) == light);
	CHECK(!near(solar::localTime(s, 12, 0.5f), solar::localTime(s, 13, 0.5f), 0.1f)); // (the day isn't 24 hours)
}

namespace {

bool near(float a, float b, float tolerance)
{
	return std::fabs(a - b) <= tolerance;
}

u32 light(const SkySolar &s, float time_of_day)
{
	return time_to_daynight_ratio(solar::apparentTime(s, 0, time_of_day) * 24000, true);
}

} // namespace
