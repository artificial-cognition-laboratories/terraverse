// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/test.h"

#include "src/client/app/shell/lab/common/shelf.h"
#include "src/client/app/shell/lab/faunagen/bench.h"
#include "src/client/app/shell/lab/faunagen/specimen.h"
#include "src/engine/platform/system/filesys.h"
#include <fstream>
#include <stdexcept>

using namespace lab::faunagen;

/*
	The faunagen lab's bench and favourites (planning/sprint-175-faunagen-lab.md):
	a specimen written out is the same creature; a held gene stays through rolls
	and neighbours; a move can be taken back; and favourites are kept in their
	file (lab/common/shelf, which floragen moves onto next).
*/
class TestFaunagenLab : public TestBase {
public:
	TestFaunagenLab() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestFaunagenLab"; }

	void runTests(IGameDef *gamedef);
	void testSpecimenRoundTrips();
	void testHeldGenesStay();
	void testNeighboursMoveAStride();
	void testBackUndoes();
	void testRefused();
	void testShelfKeeps();
};

static TestFaunagenLab g_test_instance;

void TestFaunagenLab::runTests(IGameDef *gamedef)
{
	TEST(testSpecimenRoundTrips);
	TEST(testHeldGenesStay);
	TEST(testNeighboursMoveAStride);
	TEST(testBackUndoes);
	TEST(testRefused);
	TEST(testShelfKeeps);
}

// Written and read back (through text, as candidates.json keeps it), a specimen is the same creature to the bit
void TestFaunagenLab::testSpecimenRoundTrips()
{
	Bench bench;
	for (const fauna::Preset &p : fauna::row(fauna::Plan::Quadruped).presets) {
		bench.start(p.name);
		bench.roll(Bench::Roll::Anywhere);
		bench.individual(2);
		const Specimen &s = bench.current();
		Json::StreamWriterBuilder writer;
		const std::string text = Json::writeString(writer, specimen::json(s));
		Json::Value json;
		std::string errors;
		std::istringstream in(text);
		UASSERT(Json::parseFromStream(Json::CharReaderBuilder(), in, &json, &errors));
		const Specimen back = specimen::read(json);
		UASSERT(back.creature.genes == s.creature.genes);
		UASSERT(back.creature.coat.back == s.creature.coat.back && back.creature.coat.feet == s.creature.coat.feet);
		UASSERT(back.preset == s.preset && back.individual == 2);
		UASSERT(specimen::hash(back) == specimen::hash(s));
	}
}

// A held gene, and a held coat, stay through rolls (in its kind and anywhere) and in every neighbour
void TestFaunagenLab::testHeldGenesStay()
{
	Bench bench;
	bench.gene("legs", 0.5);
	bench.hold("legs", Bench::Hold::Held);
	bench.hold("coat", Bench::Hold::Held);
	const uint32_t back = bench.current().creature.coat.back;
	const size_t legs = fauna::gene(fauna::Plan::Quadruped, "legs");
	for (const Bench::Roll how : { Bench::Roll::Kind, Bench::Roll::Anywhere }) {
		bench.roll(how);
		UASSERT(bench.current().creature.genes[legs] == 0.5f);
		UASSERT(bench.current().creature.coat.back == back);
		for (const Specimen &n : bench.neighbours())
			UASSERT(n.creature.genes[legs] == 0.5f && n.creature.coat.back == back);
	}
}

// Neighbours each differ, stay in their genes' ranges, say what they moved, and taking one makes it current
void TestFaunagenLab::testNeighboursMoveAStride()
{
	Bench bench;
	UASSERT(bench.neighbours().size() == Bench::NEIGHBOURS);
	const fauna::PlanRow &row = fauna::row(fauna::Plan::Quadruped);
	const Json::Value said = bench.describe()["neighbours"];
	for (size_t n = 0; n < bench.neighbours().size(); n++) {
		const Specimen &near = bench.neighbours()[n];
		UASSERT(specimen::hash(near) != specimen::hash(bench.current()));
		for (size_t i = 0; i < row.genes.size(); i++)
			UASSERT(near.creature.genes[i] >= row.genes[i].lo && near.creature.genes[i] <= row.genes[i].hi);
		UASSERT(said[(Json::ArrayIndex)n].size() > 0);
		fauna::rig(near.creature); // (and makes a body)
	}
	const uint64_t third = specimen::hash(bench.neighbours()[2]);
	bench.take(2);
	UASSERT(specimen::hash(bench.current()) == third);
}

// Back undoes each move in turn, and says when there's none left
void TestFaunagenLab::testBackUndoes()
{
	Bench bench;
	const uint64_t first = specimen::hash(bench.current());
	bench.gene("tail", 1.2);
	bench.roll(Bench::Roll::Kind);
	UASSERT(specimen::hash(bench.current()) != first);
	UASSERT(bench.back());
	UASSERT(bench.back());
	UASSERT(specimen::hash(bench.current()) == first);
	UASSERT(!bench.back());
}

void TestFaunagenLab::testRefused()
{
	Bench bench;
	EXCEPTION_CHECK(std::invalid_argument, bench.gene("wings", 1));
	EXCEPTION_CHECK(std::invalid_argument, bench.gene("legs", 7));
	EXCEPTION_CHECK(std::invalid_argument, bench.start("dragon"));
	EXCEPTION_CHECK(std::invalid_argument, bench.coat("horns", 0));
	EXCEPTION_CHECK(std::invalid_argument, bench.take(Bench::NEIGHBOURS));
	EXCEPTION_CHECK(std::invalid_argument, bench.stride(0));
	Json::Value bad = specimen::json(bench.current());
	bad["preset"] = "dragon";
	EXCEPTION_CHECK(std::runtime_error, specimen::read(bad));
	bad = specimen::json(bench.current());
	bad["coat"]["back"] = "brown";
	EXCEPTION_CHECK(std::runtime_error, specimen::read(bad));
	bad = specimen::json(bench.current());
	bad["genes"]["shoulder"] = 40;
	EXCEPTION_CHECK(std::runtime_error, specimen::read(bad));
	bad = specimen::json(bench.current());
	bad["plan"] = "bird";
	EXCEPTION_CHECK(std::runtime_error, specimen::read(bad));
}

void TestFaunagenLab::testShelfKeeps()
{
	const std::string dir = fs::TempPath() + DIR_DELIM "faunagen_lab_test";
	fs::RecursiveDelete(dir);
	fs::CreateAllDirs(dir);
	const std::string file = dir + DIR_DELIM "candidates.json";
	std::ofstream(file) << "{ \"note\": \"\", \"candidates\": [] }\n";
	const auto check = [](const Json::Value &s) { specimen::read(s); };
	Bench bench;
	bench.start("wolf");
	Json::Value about;
	about["preset"] = "wolf";
	std::string id;
	{
		std::unique_ptr<lab::Shelf> shelf = lab::Shelf::boot({ file, check });
		id = shelf->add(specimen::json(bench.current()), "a hunter?", about);
		UASSERT(id == "c001");
		UASSERT(shelf->add(specimen::json(bench.neighbours()[0]), "", about) == "c002");
		shelf->note(id, "a hunter, long legs");
		UASSERT(shelf->list().size() == 2);
		UASSERT(shelf->list()[0]["thumb"].isNull());
		UASSERT(shelf->list()[0]["about"]["preset"].asString() == "wolf");
	}
	// read again: as it was left
	std::unique_ptr<lab::Shelf> shelf = lab::Shelf::boot({ file, check });
	UASSERT(shelf->list()[0]["note"].asString() == "a hunter, long legs");
	UASSERT(specimen::hash(specimen::read(shelf->specimen(id))) == specimen::hash(bench.current()));
	shelf->remove("c002");
	UASSERT(shelf->list().size() == 1);
	EXCEPTION_CHECK(std::invalid_argument, shelf->remove("c002"));
	// a candidate that isn't a creature is refused, naming the file
	std::ofstream(file) << "{ \"candidates\": [ { \"id\": \"c1\", \"note\": \"\", \"specimen\": { \"plan\": \"bird\" } } ] }\n";
	EXCEPTION_CHECK(std::runtime_error, lab::Shelf::boot({ file, check }));
	fs::RecursiveDelete(dir);
}
