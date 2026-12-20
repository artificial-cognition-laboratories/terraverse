// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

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

// Written and read back (through text, as candidates.json keeps it), a specimen is the same creature to the bit
TEST_CASE("FaunagenLab: a specimen written out is the same creature")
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
		CHECK(Json::parseFromStream(Json::CharReaderBuilder(), in, &json, &errors));
		const Specimen back = specimen::read(json);
		CHECK(back.creature.genes == s.creature.genes);
		CHECK((back.creature.coat.back == s.creature.coat.back && back.creature.coat.feet == s.creature.coat.feet));
		CHECK((back.preset == s.preset && back.individual == 2));
		CHECK(specimen::hash(back) == specimen::hash(s));
	}
}

// A held gene, and a held coat, stay through rolls (in its kind and anywhere) and in every neighbour
TEST_CASE("FaunagenLab: held genes stay through rolls and neighbours")
{
	Bench bench;
	bench.gene("legs", 0.5);
	bench.hold("legs", Bench::Hold::Held);
	bench.hold("coat", Bench::Hold::Held);
	const uint32_t back = bench.current().creature.coat.back;
	const size_t legs = fauna::gene(fauna::Plan::Quadruped, "legs");
	for (const Bench::Roll how : { Bench::Roll::Kind, Bench::Roll::Anywhere }) {
		bench.roll(how);
		CHECK(bench.current().creature.genes[legs] == 0.5f);
		CHECK(bench.current().creature.coat.back == back);
		for (const Specimen &n : bench.neighbours())
			CHECK((n.creature.genes[legs] == 0.5f && n.creature.coat.back == back));
	}
}

// Neighbours each differ, stay in their genes' ranges, say what they moved, and taking one makes it current
TEST_CASE("FaunagenLab: neighbours move a stride")
{
	Bench bench;
	CHECK(bench.neighbours().size() == Bench::NEIGHBOURS);
	const fauna::PlanRow &row = fauna::row(fauna::Plan::Quadruped);
	const Json::Value said = bench.describe()["neighbours"];
	for (size_t n = 0; n < bench.neighbours().size(); n++) {
		const Specimen &near = bench.neighbours()[n];
		CHECK(specimen::hash(near) != specimen::hash(bench.current()));
		for (size_t i = 0; i < row.genes.size(); i++)
			CHECK((near.creature.genes[i] >= row.genes[i].lo && near.creature.genes[i] <= row.genes[i].hi));
		CHECK(said[(Json::ArrayIndex)n].size() > 0);
		fauna::rig(near.creature); // (and makes a body)
	}
	const uint64_t third = specimen::hash(bench.neighbours()[2]);
	bench.take(2);
	CHECK(specimen::hash(bench.current()) == third);
}

// Back undoes each move in turn, and says when there's none left
TEST_CASE("FaunagenLab: back undoes each move")
{
	Bench bench;
	const uint64_t first = specimen::hash(bench.current());
	bench.gene("tail", 1.2);
	bench.roll(Bench::Roll::Kind);
	CHECK(specimen::hash(bench.current()) != first);
	CHECK(bench.back());
	CHECK(bench.back());
	CHECK(specimen::hash(bench.current()) == first);
	CHECK(!bench.back());
}

TEST_CASE("FaunagenLab: what is wrong is refused")
{
	Bench bench;
	CHECK_THROWS_AS(bench.gene("wings", 1), std::invalid_argument);
	CHECK_THROWS_AS(bench.gene("legs", 7), std::invalid_argument);
	CHECK_THROWS_AS(bench.start("dragon"), std::invalid_argument);
	CHECK_THROWS_AS(bench.coat("horns", 0), std::invalid_argument);
	CHECK_THROWS_AS(bench.take(Bench::NEIGHBOURS), std::invalid_argument);
	CHECK_THROWS_AS(bench.stride(0), std::invalid_argument);
	Json::Value bad = specimen::json(bench.current());
	bad["preset"] = "dragon";
	CHECK_THROWS_AS(specimen::read(bad), std::runtime_error);
	bad = specimen::json(bench.current());
	bad["coat"]["back"] = "brown";
	CHECK_THROWS_AS(specimen::read(bad), std::runtime_error);
	bad = specimen::json(bench.current());
	bad["genes"]["shoulder"] = 40;
	CHECK_THROWS_AS(specimen::read(bad), std::runtime_error);
	bad = specimen::json(bench.current());
	bad["plan"] = "bird";
	CHECK_THROWS_AS(specimen::read(bad), std::runtime_error);
}

TEST_CASE("FaunagenLab: favourites are kept in their file")
{
	unit::Scratch scratch;
	const std::string dir = scratch.path();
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
		CHECK(id == "c001");
		CHECK(shelf->add(specimen::json(bench.neighbours()[0]), "", about) == "c002");
		shelf->note(id, "a hunter, long legs");
		CHECK(shelf->list().size() == 2);
		CHECK(shelf->list()[0]["thumb"].isNull());
		CHECK(shelf->list()[0]["about"]["preset"].asString() == "wolf");
	}
	// read again: as it was left
	std::unique_ptr<lab::Shelf> shelf = lab::Shelf::boot({ file, check });
	CHECK(shelf->list()[0]["note"].asString() == "a hunter, long legs");
	CHECK(specimen::hash(specimen::read(shelf->specimen(id))) == specimen::hash(bench.current()));
	shelf->remove("c002");
	CHECK(shelf->list().size() == 1);
	CHECK_THROWS_AS(shelf->remove("c002"), std::invalid_argument);
	// a candidate that isn't a creature is refused, naming the file
	std::ofstream(file) << "{ \"candidates\": [ { \"id\": \"c1\", \"note\": \"\", \"specimen\": { \"plan\": \"bird\" } } ] }\n";
	CHECK_THROWS_AS(lab::Shelf::boot({ file, check }), std::runtime_error);
}
