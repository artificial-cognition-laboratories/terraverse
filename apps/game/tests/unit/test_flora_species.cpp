// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/engine/build/define/species/species.h"

using namespace flora;

/*
	A world's plant species (sprint 176): its table of species, each grown as itself and its kin
	(genes/species.h), kept in their slots (species::settle), and carried as text (src/engine/build/define/species).
*/
namespace {

const uint32_t WORLD = 0x51ed;

Table starter(int count) { return tableOf(lineages(STARTER_SEED, count), "test"); }

bool same(const Lineage &a, const Lineage &b)
{
	return a.preset == b.preset && a.seed == b.seed && a.genes == b.genes && a.home == b.home && a.range == b.range &&
		a.colours.leaf == b.colours.leaf && a.cold == b.cold && a.dry == b.dry;
}

} // namespace

TEST_CASE("FloraSpecies: the same table makes the same forest")
{
	const Table t = starter(40);
	const Forest one(WORLD, t), again(WORLD, t), other(WORLD + 1, t);
	CHECK(one.all().size() == t.size() * KIN);
	bool moved = false;
	for (size_t i = 0; i < one.all().size(); i++) {
		CHECK(same(one.all()[i], again.all()[i]));
		moved = moved || one.all()[i].home != other.all()[i].home;
	}
	// (another world homes them elsewhere)
	CHECK(moved);
}

// A species added, or one gone, leaves every other's lineages, and so its plants' ids, as they were
TEST_CASE("FloraSpecies: adding or losing a species moves no other")
{
	Table t = starter(40);
	const Forest before(WORLD, t);
	t.push_back(starter(41).back());
	const Forest added(WORLD, t);
	for (size_t i = 0; i < before.all().size(); i++)
		CHECK(same(before.all()[i], added.all()[i]));
	t[3].reset();
	const Forest gone(WORLD, t);
	for (size_t i = 0; i < before.all().size(); i++)
		if (i / KIN != 3)
			CHECK(same(before.all()[i], gone.all()[i]));
	CHECK(gone.all()[3 * KIN].preset < 0);
}

// A species' kin are its own kind and name, a little apart from it, homed near it
TEST_CASE("FloraSpecies: a species' kin stay near it")
{
	const Table t = starter(40);
	const Forest f(WORLD, t);
	for (size_t s = 0; s < t.size(); s++) {
		const Lineage &self = f.all()[s * KIN];
		for (int k = 1; k < KIN; k++) {
			const Lineage &kin = f.all()[s * KIN + k];
			CHECK((kin.preset == self.preset && kin.name == self.name));
			CHECK(kin.range == self.range);
			fix away = 0;
			for (int c = 0; c < 3; c++)
				away = std::max(away, (fix)std::abs(kin.home[c] - self.home[c]));
			CHECK(away < self.range);
		}
	}
}

TEST_CASE("FloraSpecies: a refused species is named with what is wrong")
{
	Species s = *starter(1)[0];
	s.id = "test:oak";
	check(s);
	const auto refusedNaming = [](const Species &bad, const char *what) {
		try {
			check(bad);
		} catch (const std::invalid_argument &e) {
			const std::string text = e.what();
			return text.find(bad.id) != std::string::npos && text.find(what) != std::string::npos;
		}
		return false;
	};
	Species bad = s;
	bad.lineage.genes[(int)Gene::Height] = terragen::toFix(500);
	CHECK(refusedNaming(bad, "height"));
	bad = s;
	bad.lineage.cold = terragen::toFix(3);
	CHECK(refusedNaming(bad, "cold"));
	bad = s;
	bad.id = "Oak";
	CHECK_THROWS_AS(check(bad), std::invalid_argument);
	// read from its JSON, the same
	Json::Value json = species::json(s.lineage);
	json["genes"]["nothing"] = 1;
	CHECK_THROWS_AS(species::read("test:oak", json), std::invalid_argument);
	json = species::json(s.lineage);
	json["colours"]["leaf"] = "green";
	CHECK_THROWS_AS(species::read("test:oak", json), std::invalid_argument);
}

// A world's slots: kept ids where they were, a gone one empty (and back if it returns), a new one after
TEST_CASE("FloraSpecies: a world keeps its slots")
{
	const Table t = starter(3);
	const std::vector<Species> declared = { *t[0], *t[1], *t[2] };
	const species::Slots kept = { t[2]->id, std::nullopt, t[0]->id };
	const Table settled = species::settle(kept, declared);
	CHECK(settled.size() == 4);
	CHECK((settled[0]->id == t[2]->id && !settled[1] && settled[2]->id == t[0]->id && settled[3]->id == t[1]->id));
	// one gone keeps its slot
	const Table without = species::settle(species::slotsOf(settled), { *t[0], *t[1] });
	CHECK((!without[0] && without[2]->id == t[0]->id && without[3]->id == t[1]->id));
	CHECK(species::slots(species::slotsText(species::slotsOf(without))) == species::slotsOf(without));
	CHECK_THROWS_AS(species::slots("{ \"slots\": [1] }"), std::invalid_argument);
}

TEST_CASE("FloraSpecies: a table carried as text grows the same forest")
{
	Table t = starter(12);
	t[5].reset();
	const Table back = species::table(species::text(t));
	CHECK(back.size() == t.size());
	for (size_t i = 0; i < t.size(); i++) {
		CHECK(t[i].has_value() == back[i].has_value());
		if (t[i])
			CHECK((t[i]->id == back[i]->id && t[i]->lineage.genes == back[i]->lineage.genes &&
					t[i]->lineage.colours.fruit == back[i]->lineage.colours.fruit && t[i]->lineage.sodden == back[i]->lineage.sodden));
	}
	// what a world grows from it is the same
	const Forest sent(WORLD, t), read(WORLD, back);
	for (size_t i = 0; i < sent.all().size(); i++)
		CHECK(same(sent.all()[i], read.all()[i]));
}

// Species of one family share their home and range in a world (a forest's variety); one outside it has its own
TEST_CASE("FloraSpecies: a family shares its home")
{
	Table t = starter(6);
	t[1]->family = "oak";
	t[4]->family = "oak";
	const Forest f(WORLD, t);
	const Lineage &a = f.all()[1 * KIN], &b = f.all()[4 * KIN], &c = f.all()[2 * KIN];
	CHECK((a.home == b.home && a.range == b.range));
	CHECK(a.home != c.home);
	const Forest other(WORLD + 1, t);
	CHECK(other.all()[1 * KIN].home == other.all()[4 * KIN].home);
	CHECK(other.all()[1 * KIN].home != a.home);
}
