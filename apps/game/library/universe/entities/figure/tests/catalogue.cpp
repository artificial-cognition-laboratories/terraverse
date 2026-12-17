// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/universe/entities/figure/src/baked.h"
#include "library/universe/entities/figure/src/catalogue.h"
#include "library/universe/entities/figure/src/motion.h"
#include "library/universe/entities/figure/src/skeleton.h"
#include "library/universe/entities/figure/src/preview.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using namespace figure;

namespace {

// The motion store, as committed (assets/motion)
Catalogue store()
{
	return Catalogue::open(FIGURE_MOTION);
}

// It refused `text`, saying `why`.
void refuses(const std::string &text, const std::string &why)
{
	try {
		Catalogue::parse(text, "test");
		FAIL("taken: " << text.substr(0, 80));
	} catch (const CatalogueError &e) {
		CHECK_MESSAGE(std::string(e.what()).find(why) != std::string::npos, e.what());
	}
}

// A copy of the store to spoil, gone with it.
struct Copy
{
	std::filesystem::path dir = std::filesystem::temp_directory_path() / ("figure-store-" + std::to_string(std::rand()));
	Copy() { std::filesystem::copy(FIGURE_MOTION, dir, std::filesystem::copy_options::recursive); }
	~Copy() { std::filesystem::remove_all(dir); }
	// It refused this copy as it is now, saying `why`.
	void refused(const std::string &why) const
	{
		try {
			Catalogue::open(dir.string());
			FAIL("taken");
		} catch (const CatalogueError &e) {
			CHECK_MESSAGE(std::string(e.what()).find(why) != std::string::npos, e.what());
		}
	}
};

} // namespace

TEST_CASE("TheStoreHasEveryRole")
{
	const Catalogue c = store();
	for (const char *role : CYCLE_ROLES)
		CHECK(c.cycle(role).period > 0);
	for (const char *role : CLIP_ROLES)
		CHECK(c.clip(role).frames == (int)c.clip(role).at.size());
	CHECK(c.cycles().at("walk").variants.count("mocap") == 1);
}

TEST_CASE("ItRefusesWhatTheFigureCantPlay")
{
	refuses("not json", "not JSON");
	refuses("[]", "not an object");
	refuses(R"({"joints": [], "phases": 32, "cycles": {}, "clips": {}})", "joints");
	{
		Copy copy; // a role the figure plays gone
		std::filesystem::remove_all(copy.dir / "walk_back");
		copy.refused("no walk_back");
	}
	{
		Copy copy; // a clip that's neither
		std::ofstream(copy.dir / "walk" / "odd.json") << R"({"kind": "dance"})";
		copy.refused("kind");
	}
	{
		Copy copy; // a role with no default
		std::filesystem::create_directory(copy.dir / "amble");
		std::filesystem::copy(copy.dir / "walk" / "mocap.json", copy.dir / "amble" / "mocap.json");
		copy.refused("no default for amble");
	}
}

// The same catalogue, every value of it
void same(const Catalogue &a, const Catalogue &b)
{
	const auto roles = [](const auto &x, const auto &y, const auto &each) {
		REQUIRE(x.size() == y.size());
		for (const auto &[name, role] : x) {
			const auto &other = y.at(name);
			CHECK(role.chosen == other.chosen);
			REQUIRE(role.variants.size() == other.variants.size());
			for (const auto &[variant, v] : role.variants)
				each(v, other.variants.at(variant));
		}
	};
	roles(a.cycles(), b.cycles(), [](const Cycle &x, const Cycle &y) {
		CHECK((x.pace == y.pace && x.period == y.period && x.strides == y.strides && x.way == y.way && x.at == y.at &&
				x.down == y.down && x.about == y.about && x.score == y.score && x.notes == y.notes));
	});
	roles(a.clips(), b.clips(), [](const Clip &x, const Clip &y) {
		CHECK((x.fps == y.fps && x.frames == y.frames && x.off == y.off && x.back == y.back && x.hit == y.hit && x.pace == y.pace &&
				x.at == y.at && x.down == y.down && x.about == y.about && x.score == y.score && x.notes == y.notes));
	});
}

TEST_CASE("TheBakedStoreIsTheStore")
{
	Copy copy;
	baked::bake(copy.dir.string());
	same(baked::open(copy.dir.string()), store());
}

TEST_CASE("ABakeFromAnotherBuildIsRefused")
{
	const std::string b = baked::bytes(store());
	CHECK_THROWS_WITH_AS(baked::read(b.substr(0, b.size() / 2), "half"), doctest::Contains("cut short"), CatalogueError);
	std::string other = b;
	other[8] = (char)(other[8] + 1); // its version
	CHECK_THROWS_WITH_AS(baked::read(other, "other"), doctest::Contains("another build"), CatalogueError);
	CHECK_THROWS_WITH_AS(baked::read("not a bake", "text"), doctest::Contains("not a baked"), CatalogueError);
	CHECK_THROWS_WITH_AS(baked::open("/nowhere"), doctest::Contains("isn't baked"), CatalogueError);
}

TEST_CASE("ChoosingAVariantChangesOnlyThatRole")
{
	const Catalogue c = store();
	const Catalogue mocap = c.choosing("walk", "mocap");
	CHECK(mocap.cycles().at("walk").chosen == "mocap");
	CHECK(mocap.cycle("walk").pace != c.cycle("walk").pace);
	CHECK(mocap.cycle("jog").pace == c.cycle("jog").pace);
	CHECK_THROWS_AS(c.choosing("walk", "strut"), CatalogueError);
	CHECK_THROWS_AS(c.choosing("moonwalk", "mocap"), CatalogueError);
}

TEST_CASE("AClipPlayingKeepsTheCatalogueItCameFrom")
{
	Library library(store());
	const std::weak_ptr<const Catalogue> first = library.current();
	Moves moves(library);
	moves.jump();
	library.choose("walk", "mocap"); // swapped while the jump plays
	CHECK_FALSE(first.expired());    // the jump still holds what it's playing
	moves.stop();
	CHECK(first.expired());
}

TEST_CASE("DiscardingAVariantTakesItOut")
{
	const Catalogue c = store();
	// gone, and a role choosing it goes back to another
	const Catalogue chose = c.choosing("walk", "mocap");
	const Catalogue left = chose.without("walk", "mocap");
	CHECK(left.cycles().at("walk").variants.count("mocap") == 0);
	CHECK(left.cycles().at("walk").chosen != "mocap");
	CHECK_THROWS_AS(c.without("walk_back", "mocap"), CatalogueError); // (its only one)
}

TEST_CASE("APreviewPlaysAStrideAndAMoveOnTheSpot")
{
	Library library(store());
	Preview preview(library);
	// a stride: its feet go back and forth, on the spot
	preview.show("walk");
	float lowest = 1e3f, highest = -1e3f;
	for (int i = 0; i < 180; i++) {
		const Bones b = preview.step(1 / 60.f);
		lowest = std::min(lowest, b.thigh[0].turn.X);
		highest = std::max(highest, b.thigh[0].turn.X);
	}
	CHECK(highest - lowest > 20); // degrees: a leg swinging
	// a move: played through, and again after a breath (a jump: its hips rise, as recorded)
	preview.show("jump");
	float rose = 0, base = preview.step(1 / 60.f).lower.at.Y;
	int played = 0;
	bool was = false;
	for (int i = 0; i < 600; i++) {
		const float y = preview.step(1 / 60.f).lower.at.Y;
		rose = std::max(rose, y - base);
		const bool now = y - base > 0.2f;
		played += now && !was;
		was = now;
	}
	CHECK(rose > 0.3f);  // nodes: off the ground
	CHECK(played >= 2);  // and again
}

// Flying (FlightPose): fast, it's laid along the way it goes, its head first; let go of flying, it's what was asked.
TEST_CASE("FlightLaysTheBodyAlongItsWay")
{
	FlightPose flight;
	Bones upright{};
	Bones b = upright;
	for (int i = 0; i < 240; i++) // 4 s at 60 /s: eased all the way in
		b = flight.step(1 / 60.f, upright, true, v3f(0, 0, 40), 0);
	const v3f along = b.lower.matrix().rotateAndScaleVect(v3f(0, 1, 0));
	CHECK_MESSAGE(along.Z > 0.95f, "its length along +z (ahead), got " << along.X << "," << along.Y << "," << along.Z);
	// laid flat, looking level: its head's turned up off its body to look ahead, not at the ground under it
	const v3f looks = (b.lower.matrix() * b.hips.matrix() * b.chest.matrix() * b.head.matrix()).rotateAndScaleVect(v3f(0, 0, 1));
	CHECK_MESSAGE((looks.Z > 0.3f && looks.Y > -0.5f), "its head looks ahead, got " << looks.X << "," << looks.Y << "," << looks.Z);
	for (int i = 0; i < 240; i++)
		b = flight.step(1 / 60.f, upright, false, v3f(0, 0, 40), 0);
	CHECK(flight.share() < 0.01f);
}
