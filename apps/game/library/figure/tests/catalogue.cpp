// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/figure/catalogue.h"
#include "library/figure/motion.h"
#include "library/figure/skeleton.h"
#include <fstream>
#include <sstream>

using namespace figure;

namespace {

// The motion.json bun bake:motion wrote (assets/game, as committed)
std::string baked()
{
	std::ifstream in(FIGURE_MOTION_JSON, std::ios::binary);
	REQUIRE(in);
	std::ostringstream text;
	text << in.rdbuf();
	return text.str();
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

} // namespace

TEST_CASE("TheBakedCatalogueHasEveryRole")
{
	const Catalogue c = Catalogue::parse(baked(), "motion.json");
	for (const char *role : CYCLE_ROLES)
		CHECK(c.cycle(role).period > 0);
	for (const char *role : CLIP_ROLES)
		CHECK(c.clip(role).frames == (int)c.clip(role).at.size());
	// the generated gaits chosen, the mocap they replaced kept beside them
	CHECK(c.cycle("walk").about.rfind("Kimodo", 0) == 0);
	CHECK(c.cycles().at("walk").variants.count("mocap") == 1);
}

TEST_CASE("ItRefusesWhatTheFigureCantPlay")
{
	refuses("not json", "not JSON");
	refuses("[]", "not an object");
	refuses(R"({"joints": [], "phases": 32, "cycles": {}, "clips": {}})", "joints");
	std::string text = baked();
	// a role the figure plays gone
	const std::string walk = "\"walk\":";
	text.replace(text.find(walk), walk.size(), "\"amble\":");
	refuses(text, "no walk");
}

TEST_CASE("ChoosingAVariantChangesOnlyThatRole")
{
	const Catalogue c = Catalogue::parse(baked(), "motion.json");
	const Catalogue mocap = c.choosing("walk", "mocap");
	CHECK(mocap.cycles().at("walk").chosen == "mocap");
	CHECK(mocap.cycle("walk").pace != c.cycle("walk").pace);
	CHECK(mocap.cycle("jog").pace == c.cycle("jog").pace);
	CHECK_THROWS_AS(c.choosing("walk", "strut"), CatalogueError);
	CHECK_THROWS_AS(c.choosing("moonwalk", "mocap"), CatalogueError);
}

TEST_CASE("AClipPlayingKeepsTheCatalogueItCameFrom")
{
	Library library(Catalogue::parse(baked(), "motion.json"));
	const std::weak_ptr<const Catalogue> first = library.current();
	Moves moves(library);
	moves.jump();
	library.choose("walk", "mocap"); // swapped while the jump plays
	CHECK_FALSE(first.expired());    // the jump still holds what it's playing
	moves.stop();
	CHECK(first.expired());
}

TEST_CASE("CandidatesSitBesideWhatShips")
{
	const Catalogue c = Catalogue::parse(baked(), "motion.json");
	// a candidates file has some roles, not all: only partial will take it
	std::string text = baked();
	const std::string walk = "\"walk\":";
	text.replace(text.find(walk), walk.size(), "\"amble\":");
	CHECK_THROWS_AS(Catalogue::parse(text, "test"), CatalogueError);
	const Catalogue partial = Catalogue::parse(text, "test", Catalogue::Whole::PARTIAL);
	const Catalogue both = c.with(partial);
	CHECK(both.cycles().count("amble") == 1);                                     // a role it hadn't, whole
	CHECK(both.cycles().at("walk").chosen == c.cycles().at("walk").chosen);       // one it had keeps its choice
	// rejected: gone, and a role choosing it goes back to another
	const Catalogue chose = c.choosing("walk", "mocap");
	const Catalogue left = chose.without("walk", "mocap");
	CHECK(left.cycles().at("walk").variants.count("mocap") == 0);
	CHECK(left.cycles().at("walk").chosen != "mocap");
	CHECK_THROWS_AS(c.without("sprint", c.cycles().at("sprint").chosen), CatalogueError); // (its only one)
}
