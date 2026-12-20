// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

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
namespace {

int geneIndex(const char *id);

} // namespace

// Written and read back, a specimen is the same plant: every gene, colour and tolerance, to the last fixed bit
TEST_CASE("FloragenLab: a specimen written out and read back is the same plant")
{
	Bench bench;
	for (int p = 0; p < (int)flora::presets().size(); p++) {
		bench.start(p, 77 + p);
		bench.roll(Bench::Roll::Anywhere);
		const Specimen &s = bench.current();
		const Specimen back = specimen::read(specimen::json(s));
		CHECK(back.lineage.genes == s.lineage.genes);
		CHECK(back.lineage.preset == s.lineage.preset);
		CHECK((back.lineage.colours.leaf == s.lineage.colours.leaf && back.lineage.colours.fruit == s.lineage.colours.fruit));
		CHECK((back.lineage.cold == s.lineage.cold && back.lineage.sodden == s.lineage.sodden));
		CHECK(specimen::hash(back) == specimen::hash(s));
		const flora::Traits a = specimen::traits(s), b = specimen::traits(back);
		CHECK((a.lives == b.lives && a.genes == b.genes));
	}
	// its ground too; one kept before there was ground stands on the flat
	bench.stand({ ground::shapeOf("cliff"), 0.3 });
	const Specimen back = specimen::read(specimen::json(bench.current()));
	CHECK((back.ground.shape == ground::shapeOf("cliff") && back.ground.steep == 0.3));
	Json::Value old = specimen::json(bench.current());
	old.removeMember("ground");
	CHECK(specimen::read(old).ground.shape == ground::shapeOf("flat"));
	CHECK_THROWS_AS(bench.stand({ 0, 1.5 }), std::invalid_argument);
	CHECK_THROWS_AS(ground::shapeOf("moon"), std::runtime_error);
}

TEST_CASE("FloragenLab: a held gene stays through rolls and neighbours")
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
		CHECK(bench.current().lineage.genes[geneIndex(ID)] == terragen::toFix(20));
		CHECK(bench.current().lineage.colours.leaf == leaf);
		for (const Specimen &n : bench.neighbours())
			CHECK(n.lineage.genes[geneIndex(ID)] == terragen::toFix(20));
	}
}

// Each neighbour differs from the plant, in only the genes it says (or its colours), and stays in each gene's range
TEST_CASE("FloragenLab: each neighbour differs in only the genes it names")
{
	Bench bench;
	bench.start(6, 3); // a shrub
	CHECK(bench.neighbours().size() == Bench::NEIGHBOURS);
	const Json::Value said = bench.describe()["neighbours"];
	for (size_t n = 0; n < bench.neighbours().size(); n++) {
		const Specimen &near = bench.neighbours()[n];
		CHECK(specimen::hash(near) != specimen::hash(bench.current()));
		int moved = 0;
		for (int g = 0; g < (int)flora::Gene::Count; g++) {
			const flora::GeneInfo &info = flora::GENES[g];
			CHECK((near.lineage.genes[g] >= info.lo && near.lineage.genes[g] <= info.hi));
			if (near.lineage.genes[g] == bench.current().lineage.genes[g])
				continue;
			moved++;
			bool named = false;
			for (const Json::Value &id : said[(Json::ArrayIndex)n])
				named = named || id.asString() == info.id;
			CHECK(named);
		}
		CHECK((moved > 0 || said[(Json::ArrayIndex)n][0].asString() == "colours"));
	}
	// taken, a neighbour is the plant
	const uint64_t third = specimen::hash(bench.neighbours()[2]);
	bench.take(2);
	CHECK(specimen::hash(bench.current()) == third);
}

TEST_CASE("FloragenLab: back takes a move back")
{
	Bench bench;
	bench.start(1, 9);
	const uint64_t first = specimen::hash(bench.current());
	bench.roll(Bench::Roll::Kind);
	bench.take(0);
	CHECK(specimen::hash(bench.current()) != first);
	CHECK(bench.back());
	CHECK(bench.back());
	CHECK(specimen::hash(bench.current()) == first);
}

TEST_CASE("FloragenLab: what is not a gene, a kind or a colour is refused")
{
	Bench bench;
	CHECK_THROWS_AS(bench.gene("no such gene", 1), std::invalid_argument);
	CHECK_THROWS_AS(bench.gene(flora::GENES[(int)flora::Gene::Woody].id, 7), std::invalid_argument);
	CHECK_THROWS_AS(bench.start(-1, 1), std::invalid_argument);
	CHECK_THROWS_AS(bench.take(Bench::NEIGHBOURS), std::invalid_argument);
	CHECK_THROWS_AS(bench.stride(0), std::invalid_argument);
	Json::Value bad = specimen::json(bench.current());
	bad["lineage"]["kind"] = "nothing";
	CHECK_THROWS_AS(specimen::read(bad), std::runtime_error);
	bad = specimen::json(bench.current());
	bad["lineage"]["colours"]["leaf"] = "green";
	CHECK_THROWS_AS(specimen::read(bad), std::runtime_error);
}

TEST_CASE("FloragenLab: favourites are kept in their file, and a broken file is refused")
{
	const unit::Scratch scratch;
	const std::string dir = scratch.path();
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
		CHECK(id == "c001");
		CHECK(shelf->add(specimen::json(bench.neighbours()[0]), "", about) == "c002");
		shelf->note(id, "a hazel, berries");
		CHECK(shelf->list().size() == 2);
		CHECK(shelf->list()[0]["thumb"].isNull());
		CHECK(shelf->list()[0]["about"]["size"].asString() == "bush");
	}
	// read again: as it was left
	std::unique_ptr<lab::Shelf> shelf = lab::Shelf::boot({ file, check });
	CHECK(shelf->list()[0]["note"].asString() == "a hazel, berries");
	CHECK(specimen::hash(specimen::read(shelf->specimen(id))) == specimen::hash(bench.current()));
	shelf->remove("c002");
	CHECK(shelf->list().size() == 1);
	CHECK_THROWS_AS(shelf->remove("c002"), std::invalid_argument);
	CHECK(shelf->add(specimen::json(bench.current()), "", about) == "c002");
	// a broken file is refused, naming itself
	std::ofstream(file) << "{ \"candidates\": [ { \"id\": \"c1\" } ] }\n";
	CHECK_THROWS_AS(lab::Shelf::boot({ file, check }), std::runtime_error);
}

// The game's species edited (sprints 176, 178): a favourite added named by its lineage, beside the ones there; added
// again, that species changed; a species saved, made new, renamed and removed, each as the mod reads it back; a name or
// a lineage that isn't one refused, changing nothing
TEST_CASE("FloragenLab: the game's species are added, saved, renamed and removed as the mod reads them")
{
	const unit::Scratch scratch;
	const std::string dir = scratch.path(), file = dir + DIR_DELIM "species.json";
	std::ofstream(file) << "{ \"species\": {} }";
	const std::unique_ptr<Game> game = Game::boot({ /* file */ file, /* thumbs */ dir + DIR_DELIM "thumbs" });
	Bench bench;
	flora::Lineage lineage = bench.current().lineage;
	lineage.name = "Hazel Nut";
	CHECK(game->add("c001", lineage) == "hazelnut");
	CHECK(game->add("c002", lineage) == "hazelnut2");
	lineage.cold = terragen::ratio(1, 2);
	CHECK(game->add("c001", lineage) == "hazelnut");
	CHECK((game->added().size() == 2 && game->added().at("c002") == "flora:hazelnut2"));
	CHECK((game->lineageOf("hazelnut").cold == terragen::ratio(1, 2) && game->lineageOf("hazelnut").name == "hazelnut"));
	// saved new, renamed (its favourite following it), removed (its favourite no longer added)
	game->save("bramble", lineage);
	CHECK((game->has("bramble") && game->list().size() == 3));
	game->rename("hazelnut2", "cobnut");
	CHECK((!game->has("hazelnut2") && game->lineageOf("cobnut").name == "cobnut" && game->added().at("c002") == "flora:cobnut"));
	game->remove("hazelnut");
	CHECK((!game->has("hazelnut") && game->added().size() == 1));
	// as the mod reads it back
	const std::unique_ptr<Game> again = Game::boot({ /* file */ file, /* thumbs */ dir + DIR_DELIM "thumbs" });
	CHECK((again->added() == game->added() && again->list().size() == 2));
	std::ifstream in(file);
	Json::Value json;
	in >> json;
	CHECK(species::read("flora:bramble", json["species"]["bramble"]).lineage.cold == terragen::ratio(1, 2));
	// refused, nothing changed: a name that isn't one, one taken, one there isn't, a lineage that isn't whole
	CHECK_THROWS_AS(game->save("Big Oak", lineage), std::invalid_argument);
	CHECK_THROWS_AS(game->save("9oak", lineage), std::invalid_argument);
	CHECK_THROWS_AS(game->rename("bramble", "cobnut"), std::invalid_argument);
	CHECK_THROWS_AS(game->remove("oak"), std::invalid_argument);
	CHECK_THROWS_AS(game->lineageOf("oak"), std::invalid_argument);
	lineage.genes[0] = terragen::toFix(100000);
	CHECK_THROWS_AS(game->save("oak", lineage), std::invalid_argument);
	CHECK((game->list().size() == 2 && !game->has("oak")));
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
