// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/render/sound/src/catalogue.h"
#include "library/render/sound/src/pick.h"
#include <filesystem>
#include <fstream>
#include <set>

using namespace sound;

namespace {

// A small store: steps on three loose grounds and one solid, a dig on one.
const char *STORE = R"({
	"version": 1,
	"sets": [
		{"event": "step", "name": "gravel", "matter": {"hold": "loose", "grain": 20, "density": 2650},
			"grains": [{"file": "step/gravel/0.ogg", "seconds": 0.3, "peak": -3}, {"file": "step/gravel/1.ogg", "seconds": 0.3, "peak": -3},
				{"file": "step/gravel/2.ogg", "seconds": 0.3, "peak": -3}]},
		{"event": "step", "name": "sand", "matter": {"hold": "loose", "grain": 0.3, "density": 2650},
			"grains": [{"file": "step/sand/0.ogg", "seconds": 0.3, "peak": -3}]},
		{"event": "step", "name": "snow", "matter": {"hold": "loose", "grain": 0.5, "density": 917},
			"grains": [{"file": "step/snow/0.ogg", "seconds": 0.3, "peak": -3}]},
		{"event": "step", "name": "wood", "matter": {"hold": "solid", "density": 1500, "hardness": 2},
			"grains": [{"file": "step/wood/0.ogg", "seconds": 0.3, "peak": -3}]},
		{"event": "step", "name": "rock", "matter": {"hold": "solid", "density": 2700, "hardness": 6},
			"grains": [{"file": "step/rock/0.ogg", "seconds": 0.3, "peak": -3}]},
		{"event": "step", "name": "rock-soft", "matter": {"hold": "solid", "density": 2700, "hardness": 6}, "force": 0.3,
			"grains": [{"file": "step/rock-soft/0.ogg", "seconds": 0.2, "peak": -3}]},
		{"event": "step", "name": "rock-hard", "matter": {"hold": "solid", "density": 2700, "hardness": 6}, "force": 3,
			"grains": [{"file": "step/rock-hard/0.ogg", "seconds": 0.3, "peak": -3}]},
		{"event": "dig", "name": "soil", "matter": {"hold": "loose", "grain": 0.01, "density": 2650},
			"grains": [{"file": "dig/soil/0.ogg", "seconds": 0.8, "peak": -3, "made": {"seed": 1}}]}
	]
})";

Catalogue store()
{
	return Catalogue::parse(STORE, "test");
}

std::string found(const Catalogue &c, const char *event, Matter m, float force = 1)
{
	const Set *s = c.find(event, m, force);
	return s ? s->name : "none";
}

void refuses(const std::string &text, const std::string &why)
{
	try {
		Catalogue::parse(text, "test");
		FAIL("taken: " << text.substr(0, 80));
	} catch (const SoundError &e) {
		CHECK_MESSAGE(std::string(e.what()).find(why) != std::string::npos, e.what());
	}
}

std::string one(const std::string &set)
{
	return R"({"version": 1, "sets": [)" + set + "]}";
}

} // namespace

TEST_CASE("ReadsAStore")
{
	const Catalogue c = store();
	REQUIRE(c.sets().size() == 8);
	CHECK(c.sets()[0].grains.size() == 3);
	CHECK(c.sets()[0].matter->grain == 20);
	CHECK(!c.sets()[3].matter->grain);
}

TEST_CASE("RefusesWhatIsntAStore")
{
	refuses("{", "not JSON");
	refuses(R"({"version": 2, "sets": []})", "version");
	refuses(R"({"version": 1, "sets": [], "extra": 1})", "extra isn't a field");
	refuses(one(R"({"event": "step", "name": "x", "matter": {"hold": "mushy"}, "grains": [{"file": "a.ogg", "seconds": 1, "peak": 0}]})"), "hold mushy");
	refuses(one(R"({"event": "step", "name": "x", "matter": {"hold": "loose"}, "grains": []})"), "has no grains");
	refuses(one(R"({"event": "step", "name": "x", "matter": {"hold": "loose", "grain": 0}, "grains": [{"file": "a.ogg", "seconds": 1, "peak": 0}]})"), "above 0");
	refuses(one(R"({"event": "step", "name": "x", "matter": {"hold": "loose"}, "grains": [{"file": "../a.ogg", "seconds": 1, "peak": 0}]})"), "within the store");
	refuses(one(R"({"event": "step", "name": "x", "matter": {"hold": "loose"}, "grains": [{"file": "a.ogg", "seconds": 1, "peak": 0, "loud": 1}]})"), "loud isn't");
	const std::string twice = R"({"event": "step", "name": "x", "matter": {"hold": "loose"}, "grains": [{"file": "a.ogg", "seconds": 1, "peak": 0}]})";
	refuses(one(twice + "," + twice), "there twice");
}

TEST_CASE("OpenRefusesAMissingGrain")
{
	const std::filesystem::path dir = std::filesystem::temp_directory_path() / "sound-store-test";
	std::filesystem::create_directories(dir);
	std::ofstream(dir / "sound.json") << one(R"({"event": "step", "name": "x", "matter": {"hold": "loose"}, "grains": [{"file": "a.ogg", "seconds": 1, "peak": 0}]})");
	try {
		Catalogue::open(dir.string());
		FAIL("taken");
	} catch (const SoundError &e) {
		CHECK(std::string(e.what()).find("a.ogg, which isn't there") != std::string::npos);
	}
	std::ofstream(dir / "a.ogg") << "x";
	CHECK(Catalogue::open(dir.string()).sets().size() == 1);
	std::filesystem::remove_all(dir);
}

TEST_CASE("AGroundFindsItsNearestSet")
{
	const Catalogue c = store();
	// gravel (blends.json: 20 mm), a sand pile, a silt soil (nearest sand of what's there), snow (loose water ice)
	CHECK(found(c, "step", {Hold::LOOSE, 20.0f, 2650.0f, {}}) == "gravel");
	CHECK(found(c, "step", {Hold::LOOSE, 0.25f, 2650.0f, {}}) == "sand");
	CHECK(found(c, "step", {Hold::LOOSE, 0.01f, 2650.0f, {}}) == "sand");
	CHECK(found(c, "step", {Hold::LOOSE, 0.4f, 917.0f, {}}) == "snow");
	// a log and granite: solid, told apart by what they're made of
	CHECK(found(c, "step", {Hold::SOLID, {}, 1500.0f, 2.0f}) == "wood");
	CHECK(found(c, "step", {Hold::SOLID, {}, 2650.0f, 6.5f}) == "rock");
	// held another way, never a solid's or loose ground's sound: leaves are wood, but not a plank
	CHECK(found(c, "step", {Hold::FOLIAGE, {}, 1500.0f, 2.0f}) == "none");
	// an event the store has nothing for
	CHECK(found(c, "chop", {Hold::SOLID, {}, 1500.0f, 2.0f}) == "none");
	// a loose ground whose grain isn't known still finds a loose set
	CHECK(found(c, "dig", {Hold::LOOSE, {}, 2650.0f, {}}) == "soil");
}

TEST_CASE("HowHardChoosesAmongOneSurfacesTakes")
{
	const Catalogue c = store();
	const Matter granite{Hold::SOLID, {}, 2650.0f, 6.5f};
	CHECK(found(c, "step", granite, 1.0f) == "rock");
	CHECK(found(c, "step", granite, 0.2f) == "rock-soft");
	CHECK(found(c, "step", granite, 0.6f) == "rock"); // nearer 1 than 0.3, as a ratio
	CHECK(found(c, "step", granite, 9.0f) == "rock-hard");
	// never another surface for being nearer in force: wood has only its ordinary takes
	CHECK(found(c, "step", {Hold::SOLID, {}, 1500.0f, 2.0f}, 3.0f) == "wood");
	CHECK(c.sets()[0].force == 1); // unsaid, an ordinary blow
}

TEST_CASE("NeverTheSameGrainTwiceRunning")
{
	const Catalogue c = store();
	const Set &gravel = c.sets()[0];
	Picker picker({.seed = 7});
	const Grain *last = nullptr;
	std::set<std::string> heard;
	for (int i = 0; i < 300; i++) {
		const Grain &g = picker.next(gravel);
		CHECK(&g != last);
		last = &g;
		heard.insert(g.file);
	}
	CHECK(heard.size() == 3);
	// a set of one plays its one
	const Set &sand = c.sets()[1];
	CHECK(picker.next(sand).file == picker.next(sand).file);
}

TEST_CASE("NoTwoPlaysAlike")
{
	Picker picker({.seed = 5});
	float low = 2, high = 0, quiet = 2, loud = 0;
	for (int i = 0; i < 500; i++) {
		const Voice v = picker.vary();
		low = std::min(low, v.pitch), high = std::max(high, v.pitch);
		quiet = std::min(quiet, v.gain), loud = std::max(loud, v.gain);
		CHECK(v.highs == 1);
	}
	CHECK(low >= 0.97f);
	CHECK(high <= 1.03f);
	CHECK(high - low > 0.04f); // it does vary
	CHECK(quiet >= doctest::Approx(0.794f).epsilon(0.001)); // -2 dB
	CHECK(loud <= doctest::Approx(1.259f).epsilon(0.001));  // +2 dB
}

TEST_CASE("TheSameSeedPicksTheSame")
{
	const Catalogue c = store();
	Picker a({.seed = 3}), b({.seed = 3});
	for (int i = 0; i < 20; i++)
		CHECK(a.next(c.sets()[0]).file == b.next(c.sets()[0]).file);
}

TEST_CASE("TheStoreOpensAndEverySetIsFound")
{
	// as committed (assets/sound): every grain there, and each set the one its own matter finds (two sets so alike
	// that one shadows the other would never be heard)
	const Catalogue c = Catalogue::open(SOUND_STORE);
	REQUIRE(!c.sets().empty());
	for (const Set &s : c.sets()) {
		if (s.matter) // (a call isn't struck on a surface: it's found by name)
			CHECK_MESSAGE(c.find(s.event, *s.matter, s.force) == &s, s.event << "/" << s.name << " is shadowed");
		CHECK(s.grains.size() >= 4);
	}
	// footsteps on every ground the world's made of
	for (const char *ground : {"gravel", "sand", "soil", "grass", "snow", "wood", "rock", "water"}) {
		bool there = false;
		for (const Set &s : c.sets())
			there = there || (s.event == "step" && s.name == ground);
		CHECK_MESSAGE(there, "no step on " << ground);
	}
}
