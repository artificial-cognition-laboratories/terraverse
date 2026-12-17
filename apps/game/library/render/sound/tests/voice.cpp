// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/render/sound/src/voice.h"

using namespace sound;

namespace {
const Matter GRAVEL{Hold::LOOSE, 20.0f, 2650.0f, {}};
const medium::Medium EARTH{1.225f, false}, MARS{0.02f, false}, MOON{0.0f, false}, LAKE{1000.0f, true};
} // namespace

TEST_CASE("AGrainOnWhatItWasRecordedOnPlaysAsRecorded")
{
	const Voice v = shape::grain(GRAVEL, GRAVEL, 1.0f);
	CHECK(v.gain == doctest::Approx(1));
	CHECK(v.pitch == doctest::Approx(1));
	CHECK(v.highs == doctest::Approx(1));
}

TEST_CASE("AHarderBlowIsLouderAndLowerASofterOneDuller")
{
	const Voice soft = shape::grain(GRAVEL, GRAVEL, 0.25f), even = shape::grain(GRAVEL, GRAVEL, 1.0f),
			hard = shape::grain(GRAVEL, GRAVEL, 4.0f);
	CHECK(hard.gain == doctest::Approx(2)); // four times the energy, twice the amplitude
	CHECK(hard.pitch < even.pitch);
	CHECK(soft.highs < even.highs); // a blow too soft to crack: its highs never come
	CHECK(hard.highs == 1);         // (a low-pass can't add what wasn't recorded: a harder take is its own set)
}

TEST_CASE("ALighterCousinRingsHigher")
{
	const Matter pumice{Hold::LOOSE, 20.0f, 1000.0f, {}};
	CHECK(shape::grain(GRAVEL, pumice, 1.0f).pitch > 1.0f);
	CHECK(shape::grain(GRAVEL, pumice, 1.0f).pitch <= 1.25f); // a nudge, never another surface
}

TEST_CASE("NoAirNoSoundButYourOwn")
{
	CHECK(medium::through(MOON, 5, medium::Path::AIR).gain == 0);
	const Voice feet = medium::through(MOON, 1.7f, medium::Path::BODY);
	CHECK(feet.gain > 0);
	CHECK(feet.highs < 0.5f);
	// in air, your own feet are heard through it as well as anything
	CHECK(medium::through(EARTH, 1.7f, medium::Path::BODY).gain == doctest::Approx(1));
}

TEST_CASE("ThinAirIsQuieterAndLosesItsHighsSooner")
{
	const Voice earth = medium::through(EARTH, 100, medium::Path::AIR), mars = medium::through(MARS, 100, medium::Path::AIR);
	CHECK(mars.gain < 0.2f);
	CHECK(mars.highs < earth.highs);
	// near, in Earth's air, nothing lost; far, the highs go first
	CHECK(medium::through(EARTH, 1, medium::Path::AIR).highs > 0.99f);
	CHECK(earth.highs < 0.6f);
}

TEST_CASE("UnderWaterIsMuffled")
{
	const Voice v = medium::through(LAKE, 3, medium::Path::AIR);
	CHECK(v.gain > 0);
	CHECK(v.highs < 0.2f);
}

TEST_CASE("AWallMuffles")
{
	CHECK(space::blocked(0).gain == 1);
	CHECK(space::blocked(0).highs == 1);
	const Voice one = space::blocked(1), three = space::blocked(3);
	CHECK(one.highs < one.gain); // duller more than quieter
	CHECK(three.gain < one.gain);
	CHECK(space::blocked(100).gain > 0); // never quite nothing: it comes round, through the ground
}

namespace {
const Matter GRANITE{Hold::SOLID, {}, 2700.0f, 6.0f}, TURF{Hold::TURF, {}, {}, {}}, LEAVES{Hold::FOLIAGE, {}, 1500.0f, 2.0f};
constexpr int RAYS = 32;

// An ear 1.6 m over flat ground: the rays down meet it, mirror up and escape; the rest escape at once.
std::vector<space::Path> plain(const Matter &ground)
{
	std::vector<space::Path> paths;
	for (int i = 0; i < RAYS; i++) {
		const float y = 1.0f - 2.0f * (i + 0.5f) / RAYS;
		const float metres = 1.6f / -y;
		if (y < 0 && metres <= 24)
			paths.push_back({{{metres, -y, ground}}, true});
		else
			paths.push_back({{}, true});
	}
	return paths;
}
} // namespace

TEST_CASE("APlainIsNearlyDry")
{
	for (const Matter &ground : {TURF, GRANITE, GRAVEL}) {
		const space::Echo e = space::echo(plain(ground));
		CHECK(e.late == 0); // the ground, then the sky: nothing left bouncing
		CHECK(e.early < 0.1f);
		CHECK(e.decay < 0.2f);
	}
}

TEST_CASE("AStoneHallRingsLong")
{
	const space::Echo hall = space::echo(std::vector<space::Path>(RAYS, {{{6, 0.7f, GRANITE}, {6, 0.7f, GRANITE}, {6, 0.7f, GRANITE}}, false}));
	CHECK(hall.late > 0.9f);
	CHECK(hall.early > 0.5f);
	CHECK(hall.decay > 2.0f);
	CHECK(hall.delay == doctest::Approx(2 * 6.0f / 343.0f));
	CHECK(hall.after == doctest::Approx(6.0f / 343.0f));
	CHECK(hall.bright > 0.8f);
	// something met with no sound of its own is taken as stone
	const space::Echo bare = space::echo(std::vector<space::Path>(RAYS, {{{6, 0.7f, {}}, {6, 0.7f, {}}, {6, 0.7f, {}}}, false}));
	CHECK(bare.decay == doctest::Approx(space::echo(std::vector<space::Path>(RAYS, {{{6, 0.7f, Matter{Hold::SOLID, {}, {}, {}}},
			{6, 0.7f, Matter{Hold::SOLID, {}, {}, {}}}, {6, 0.7f, Matter{Hold::SOLID, {}, {}, {}}}}, false})).decay));
}

TEST_CASE("ALoneCliffSlapsBackWithNoTail")
{
	std::vector<space::Path> paths = plain(TURF);
	for (int i = 0; i < RAYS / 4; i++) // a quarter of the sky is a cliff face 20 m off, met nearly square
		if (paths[i].bounces.empty())
			paths[i] = {{{20, 0.9f, GRANITE}}, true};
	const space::Echo cliff = space::echo(paths);
	CHECK(cliff.late == 0);
	CHECK(cliff.early > 0.15f);
	CHECK(cliff.delay > 0.1f); // a slap, well behind the step
}

TEST_CASE("AWoodIsDullerAndShorterThanStone")
{
	// among trunks and under leaves: what's met is near, half of it leaves
	std::vector<space::Path> wood, cave;
	for (int i = 0; i < RAYS; i++) {
		const Matter &m = i % 2 ? LEAVES : Matter{Hold::SOLID, {}, 700.0f, 2.0f};
		wood.push_back({{{4, 0.6f, m}, {4, 0.6f, LEAVES}}, true});
		cave.push_back({{{4, 0.6f, GRANITE}, {4, 0.6f, GRANITE}, {4, 0.6f, GRANITE}}, false});
	}
	const space::Echo w = space::echo(wood), c = space::echo(cave);
	CHECK(w.bright < c.bright);
	CHECK(w.late < c.late);
	CHECK(w.late > 0); // but not nothing: a wood has its wash
	CHECK(w.decay < c.decay);
}

TEST_CASE("SoftGroundSoaksUpMore")
{
	CHECK(space::absorption({Hold::LOOSE, 0.4f, 917.0f, {}}) > space::absorption(GRAVEL)); // snow
	CHECK(space::absorption(LEAVES) > space::absorption(GRANITE));
}
