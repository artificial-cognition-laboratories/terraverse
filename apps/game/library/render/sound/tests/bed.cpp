// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/render/sound/src/around.h"
#include "library/render/sound/src/bed.h"
#include "library/render/sound/src/catalogue.h"
#include <cmath>
#include <fstream>
#include <sstream>
#include <vector>

using namespace sound;

namespace {
constexpr int RATE = 48000;

// Two seconds of the bed in a scene (the first, while it eases in, thrown away): how loud, and how bright (the
// loudness of the change from one sample to the next, against the loudness: high when its highs are strong).
struct Heard
{
	bed::Heard heard;
	float bright;
	std::vector<float> samples;
};
Heard listen(const bed::Scene &scene, std::uint32_t seed = 7)
{
	bed::Bed b({/* def */ {}, /* rate */ RATE, /* seed */ seed});
	b.scene(scene);
	std::vector<float> out(2 * RATE);
	b.render(out);
	b.render(out);
	double level = 0, change = 0;
	for (std::size_t i = 2; i < out.size(); i += 2) {
		level += double(out[i]) * out[i];
		change += double(out[i] - out[i - 2]) * (out[i] - out[i - 2]);
	}
	return {b.heard(), level > 0 ? float(std::sqrt(change / level)) : 0.0f, out};
}
} // namespace

TEST_CASE("StillAirIsSilent")
{
	const Heard h = listen({.wind = 0, .leaves = 1});
	CHECK(h.heard.total < -100);
}

TEST_CASE("TheWindRisesWithItsSpeed")
{
	const Heard breeze = listen({.wind = 4}), gale = listen({.wind = 16});
	CHECK(breeze.heard.wind > -60);
	// four times the speed: about twelve dB (amplitude follows speed), give or take a gust
	CHECK(gale.heard.wind - breeze.heard.wind == doctest::Approx(12).epsilon(0.35));
	CHECK(gale.bright > breeze.bright); // and brighter
}

TEST_CASE("LeavesNeedBothLeavesAndWind")
{
	CHECK(listen({.wind = 8, .leaves = 0}).heard.leaves < -100);
	CHECK(listen({.wind = 0, .leaves = 1}).heard.leaves < -100);
	const Heard wood = listen({.wind = 8, .leaves = 1});
	CHECK(wood.heard.leaves > -60);
	CHECK(listen({.wind = 8, .leaves = 0.3f}).heard.leaves < wood.heard.leaves);
}

TEST_CASE("ShelteredIsQuieterAndDuller")
{
	const Heard out = listen({.wind = 10, .open = 1}), in = listen({.wind = 10, .open = 0});
	CHECK(in.heard.wind < out.heard.wind - 8);
	CHECK(in.bright < out.bright);
}

TEST_CASE("NoAirNoWind")
{
	CHECK(listen({.wind = 10, .leaves = 1, .density = 0}).heard.total < -100);
}

TEST_CASE("TheWindIsHeardFromWhereItComes")
{
	const Heard left = listen({.wind = 10, .from = 1.5708f});
	double l = 0, r = 0;
	for (std::size_t i = 0; i < left.samples.size(); i += 2) {
		l += double(left.samples[i]) * left.samples[i];
		r += double(left.samples[i + 1]) * left.samples[i + 1];
	}
	CHECK(l > r);
}

TEST_CASE("TheSameSeedTheSameBed")
{
	CHECK(listen({.wind = 9, .leaves = 0.5f}, 3).samples == listen({.wind = 9, .leaves = 0.5f}, 3).samples);
	CHECK(listen({.wind = 9, .leaves = 0.5f}, 3).samples != listen({.wind = 9, .leaves = 0.5f}, 4).samples);
}

TEST_CASE("ADefReadsBackAsWritten")
{
	bed::Def d;
	d.wind.level = -20;
	d.leaves.rate = 40;
	const bed::Def back = bed::read(bed::write(d), "written");
	CHECK(back.wind.level == doctest::Approx(-20));
	CHECK(back.leaves.rate == doctest::Approx(40));
	CHECK_THROWS_AS(bed::read("{\"version\": 1}", "bare"), SoundError);
	CHECK_THROWS_AS(bed::read(bed::write(d).replace(bed::write(d).find("\"howl\""), 6, "\"hoowl\""), "typo"), SoundError);
}

TEST_CASE("TheStoresBedReads")
{
	std::ifstream in(std::string(SOUND_STORE) + "/beds.json");
	REQUIRE(in);
	std::stringstream text;
	text << in.rdbuf();
	CHECK_NOTHROW(bed::read(text.str(), "beds.json"));
}

TEST_CASE("EachPlaceIsWhatItSays")
{
	using space::places::Place;
	const auto around = [](Place p) { return space::around(space::places::paths(p)); };
	const auto echo = [](Place p) { return space::echo(space::places::paths(p)); };
	CHECK(around(Place::PLAIN).open == doctest::Approx(1));
	CHECK(around(Place::PLAIN).leaves == 0);
	CHECK(around(Place::WOOD).leaves > 0.5f);
	CHECK(around(Place::HALL).open == 0);
	CHECK(around(Place::CAVE).open < 0.2f);
	CHECK(echo(Place::PLAIN).late == 0);
	CHECK(echo(Place::CLIFF).early > echo(Place::PLAIN).early);
	CHECK(echo(Place::HALL).decay > echo(Place::WOOD).decay);
	CHECK(echo(Place::CAVE).late > 0);
	for (const auto &n : space::places::ALL)
		CHECK(space::places::named(n.name) == n.place);
	CHECK(!space::places::named("moon"));
}
