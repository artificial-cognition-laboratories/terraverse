// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/app/shell/lab/floragen/bench.h"
#include "src/client/app/shell/lab/floragen/ground.h"
#include "src/client/app/shell/lab/common/shelf.h"
#include "src/client/app/shell/lab/floragen/specimen.h"
#include "src/client/app/shell/lab/floragen/game.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/build/define/species/species.h"
#include <fstream>
#include <stdexcept>

using namespace lab::floragen;

/*
	The floragen lab's bench and favourites (planning/sprint-173-floragen-lab.md):
	a specimen written out regrows exactly; a held gene stays through rolls and
	neighbours; a move can be taken back; and favourites are kept in their file.
*/
class TestFloragenLab : public TestBase {
public:
	TestFloragenLab() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFloragenLab"; }

	void runTests(IGameDef *gamedef);
	void testSpecimenRoundTrips();
	void testHeldGenesStay();
	void testNeighboursMoveAStride();
	void testBackUndoes();
	void testRefused();
	void testShelfKeeps();
	void testAddedToGame();
};

static TestFloragenLab g_test_instance;

void TestFloragenLab::runTests(IGameDef *gamedef)
{
	TEST(testSpecimenRoundTrips);
	TEST(testHeldGenesStay);
	TEST(testNeighboursMoveAStride);
	TEST(testBackUndoes);
	TEST(testRefused);
	TEST(testShelfKeeps);
	TEST(testAddedToGame);
}

namespace {

int geneIndex(const char *id)
{
	for (int g = 0; g < (int)flora::Gene::Count; g++)
		if (std::string(id) == flora::GENES[g].id)
			return g;
	throw std::invalid_argument(id);
}

} // namespace

// Written and read back, a specimen is the same plant: every gene, colour and tolerance, to the last fixed bit
void TestFloragenLab::testSpecimenRoundTrips()
{
	Bench bench;
	for (int p = 0; p < (int)flora::presets().size(); p++) {
		bench.start(p, 77 + p);
		bench.roll(Bench::Roll::Anywhere);
		const Specimen &s = bench.current();
		const Specimen back = specimen::read(specimen::json(s));
		UASSERT(back.lineage.genes == s.lineage.genes);
		UASSERT(back.lineage.preset == s.lineage.preset);
		UASSERT(back.lineage.colours.leaf == s.lineage.colours.leaf && back.lineage.colours.fruit == s.lineage.colours.fruit);
		UASSERT(back.lineage.cold == s.lineage.cold && back.lineage.sodden == s.lineage.sodden);
		UASSERT(specimen::hash(back) == specimen::hash(s));
		const flora::Traits a = specimen::traits(s), b = specimen::traits(back);
		UASSERT(a.lives == b.lives && a.genes == b.genes);
	}
	// its ground too; one kept before there was ground stands on the flat
	bench.stand({ ground::shapeOf("cliff"), 0.3 });
	const Specimen back = specimen::read(specimen::json(bench.current()));
	UASSERT(back.ground.shape == ground::shapeOf("cliff") && back.ground.steep == 0.3);
	Json::Value old = specimen::json(bench.current());
	old.removeMember("ground");
	UASSERT(specimen::read(old).ground.shape == ground::shapeOf("flat"));
	EXCEPTION_CHECK(std::invalid_argument, bench.stand({ 0, 1.5 }));
	EXCEPTION_CHECK(std::runtime_error, ground::shapeOf("moon"));
}

void TestFloragenLab::testHeldGenesStay()
{
	Bench bench;
	bench.start(0, 5);
	const char *ID = flora::GENES[(int)flora::Gene::Height].id;
	bench.gene(ID, 20);
	bench.hold(ID, Bench::Hold::Held);
	bench.hold("colours", Bench::Hold::Held);
	const uint32_t leaf = bench.current().lineage.colours.leaf;
	for (int k = 0; k < 6; k++) {
		bench.roll(k % 2 ? Bench::Roll::Kind : Bench::Roll::Anywhere);
		UASSERT(bench.current().lineage.genes[geneIndex(ID)] == terragen::toFix(20));
		UASSERT(bench.current().lineage.colours.leaf == leaf);
		for (const Specimen &n : bench.neighbours())
			UASSERT(n.lineage.genes[geneIndex(ID)] == terragen::toFix(20));
	}
}

// Each neighbour differs from the plant, in only the genes it says (or its colours), and stays in each gene's range
void TestFloragenLab::testNeighboursMoveAStride()
{
	Bench bench;
	bench.start(6, 3); // a shrub
	UASSERT(bench.neighbours().size() == Bench::NEIGHBOURS);
	const Json::Value said = bench.describe()["neighbours"];
	for (size_t n = 0; n < bench.neighbours().size(); n++) {
		const Specimen &near = bench.neighbours()[n];
		UASSERT(specimen::hash(near) != specimen::hash(bench.current()));
		int moved = 0;
		for (int g = 0; g < (int)flora::Gene::Count; g++) {
			const flora::GeneInfo &info = flora::GENES[g];
			UASSERT(near.lineage.genes[g] >= info.lo && near.lineage.genes[g] <= info.hi);
			if (near.lineage.genes[g] == bench.current().lineage.genes[g])
				continue;
			moved++;
			bool named = false;
			for (const Json::Value &id : said[(Json::ArrayIndex)n])
				named = named || id.asString() == info.id;
			UASSERT(named);
		}
		UASSERT(moved > 0 || said[(Json::ArrayIndex)n][0].asString() == "colours");
	}
	// taken, a neighbour is the plant
	const uint64_t third = specimen::hash(bench.neighbours()[2]);
	bench.take(2);
	UASSERT(specimen::hash(bench.current()) == third);
}

void TestFloragenLab::testBackUndoes()
{
	Bench bench;
	bench.start(1, 9);
	const uint64_t first = specimen::hash(bench.current());
	bench.roll(Bench::Roll::Kind);
	bench.take(0);
	UASSERT(specimen::hash(bench.current()) != first);
	UASSERT(bench.back());
	UASSERT(bench.back());
	UASSERT(specimen::hash(bench.current()) == first);
}

void TestFloragenLab::testRefused()
{
	Bench bench;
	EXCEPTION_CHECK(std::invalid_argument, bench.gene("no such gene", 1));
	EXCEPTION_CHECK(std::invalid_argument, bench.gene(flora::GENES[(int)flora::Gene::Woody].id, 7));
	EXCEPTION_CHECK(std::invalid_argument, bench.start(-1, 1));
	EXCEPTION_CHECK(std::invalid_argument, bench.take(Bench::NEIGHBOURS));
	EXCEPTION_CHECK(std::invalid_argument, bench.stride(0));
	Json::Value bad = specimen::json(bench.current());
	bad["lineage"]["kind"] = "nothing";
	EXCEPTION_CHECK(std::runtime_error, specimen::read(bad));
	bad = specimen::json(bench.current());
	bad["lineage"]["colours"]["leaf"] = "green";
	EXCEPTION_CHECK(std::runtime_error, specimen::read(bad));
}

void TestFloragenLab::testShelfKeeps()
{
	const std::string dir = fs::TempPath() + DIR_DELIM "floragen_lab_test";
	fs::RecursiveDelete(dir);
	fs::CreateAllDirs(dir);
	const std::string file = dir + DIR_DELIM "candidates.json";
	std::ofstream(file) << "{ \"note\": \"\", \"candidates\": [] }\n";
	Bench bench;
	bench.start(6, 11);
	const auto check = [](const Json::Value &s) { specimen::read(s); };
	Json::Value about;
	about["size"] = "bush";
	std::string id;
	{
		std::unique_ptr<lab::Shelf> shelf = lab::Shelf::boot({ file, check });
		id = shelf->add(specimen::json(bench.current()), "a hazel?", about);
		UASSERT(id == "c001");
		UASSERT(shelf->add(specimen::json(bench.neighbours()[0]), "", about) == "c002");
		shelf->note(id, "a hazel, berries");
		UASSERT(shelf->list().size() == 2);
		UASSERT(shelf->list()[0]["thumb"].isNull());
		UASSERT(shelf->list()[0]["about"]["size"].asString() == "bush");
	}
	// read again: as it was left
	std::unique_ptr<lab::Shelf> shelf = lab::Shelf::boot({ file, check });
	UASSERT(shelf->list()[0]["note"].asString() == "a hazel, berries");
	UASSERT(specimen::hash(specimen::read(shelf->specimen(id))) == specimen::hash(bench.current()));
	shelf->remove("c002");
	UASSERT(shelf->list().size() == 1);
	EXCEPTION_CHECK(std::invalid_argument, shelf->remove("c002"));
	UASSERT(shelf->add(specimen::json(bench.current()), "", about) == "c002");
	// a broken file is refused, naming itself
	std::ofstream(file) << "{ \"candidates\": [ { \"id\": \"c1\" } ] }\n";
	EXCEPTION_CHECK(std::runtime_error, lab::Shelf::boot({ file, check }));
	fs::RecursiveDelete(dir);
}

// The game's species edited (sprints 176, 178): a favourite added named by its lineage, beside the ones there; added
// again, that species changed; a species saved, made new, renamed and removed, each as the mod reads it back; a name or
// a lineage that isn't one refused, changing nothing
void TestFloragenLab::testAddedToGame()
{
	const std::string dir = getTestTempDirectory(), file = dir + DIR_DELIM "species.json";
	std::ofstream(file) << "{ \"species\": {} }";
	const std::unique_ptr<Game> game = Game::boot({ /* file */ file, /* thumbs */ dir + DIR_DELIM "thumbs" });
	Bench bench;
	flora::Lineage lineage = bench.current().lineage;
	lineage.name = "Hazel Nut";
	UASSERT(game->add("c001", lineage) == "hazelnut");
	UASSERT(game->add("c002", lineage) == "hazelnut2");
	lineage.cold = terragen::ratio(1, 2);
	UASSERT(game->add("c001", lineage) == "hazelnut");
	UASSERT(game->added().size() == 2 && game->added().at("c002") == "flora:hazelnut2");
	UASSERT(game->lineageOf("hazelnut").cold == terragen::ratio(1, 2) && game->lineageOf("hazelnut").name == "hazelnut");
	// saved new, renamed (its favourite following it), removed (its favourite no longer added)
	game->save("bramble", lineage);
	UASSERT(game->has("bramble") && game->list().size() == 3);
	game->rename("hazelnut2", "cobnut");
	UASSERT(!game->has("hazelnut2") && game->lineageOf("cobnut").name == "cobnut" && game->added().at("c002") == "flora:cobnut");
	game->remove("hazelnut");
	UASSERT(!game->has("hazelnut") && game->added().size() == 1);
	// as the mod reads it back
	const std::unique_ptr<Game> again = Game::boot({ /* file */ file, /* thumbs */ dir + DIR_DELIM "thumbs" });
	UASSERT(again->added() == game->added() && again->list().size() == 2);
	std::ifstream in(file);
	Json::Value json;
	in >> json;
	UASSERT(species::read("flora:bramble", json["species"]["bramble"]).lineage.cold == terragen::ratio(1, 2));
	// refused, nothing changed: a name that isn't one, one taken, one there isn't, a lineage that isn't whole
	EXCEPTION_CHECK(std::invalid_argument, game->save("Big Oak", lineage));
	EXCEPTION_CHECK(std::invalid_argument, game->save("9oak", lineage));
	EXCEPTION_CHECK(std::invalid_argument, game->rename("bramble", "cobnut"));
	EXCEPTION_CHECK(std::invalid_argument, game->remove("oak"));
	EXCEPTION_CHECK(std::invalid_argument, game->lineageOf("oak"));
	lineage.genes[0] = terragen::toFix(100000);
	EXCEPTION_CHECK(std::invalid_argument, game->save("oak", lineage));
	UASSERT(game->list().size() == 2 && !game->has("oak"));
	fs::RecursiveDelete(dir);
}
