// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a form's like in each material (sprint 203): held to the order a smith would put them in, on the shipped tables.
#include "library/platform/error/error.h"
#include "library/universe/matter/gear/errors.gen.h"
#include "library/universe/matter/gear/gear.h"
#include "library/vendors/doctest/doctest.h"
#include <json/json.h>
#include <cstdio>
#include <fstream>

using gear::Form;
using gear::Material;
using gear::Materials;
using gear::Worked;

namespace {

const Materials &table()
{
	static const Materials t = Materials::load(MATTER_DATA);
	return t;
}

Json::Value forms()
{
	std::ifstream in(FORMS_DATA);
	Json::Value v;
	REQUIRE(Json::parseFromStream(Json::CharReaderBuilder(), in, &v, nullptr));
	return v["forms"];
}

Form form(const char *id) { return table().form(id, forms()[id]); }

const Material &material(const char *id)
{
	const Material *m = table().find(id);
	REQUIRE_MESSAGE(m, id);
	return *m;
}

Worked in(const char *f, const char *m) { return table().work(form(f), material(m)); }

} // namespace

TEST_CASE("the shipped materials are read, each as dense as what it is")
{
	CHECK(table().all().size() == 34);
	CHECK(material("steel").density == doctest::Approx(7850));
	CHECK(material("brass").density == doctest::Approx(8260).epsilon(0.02)); // a blend's, by its parts' volumes
	CHECK(material("tungsten_carbide").density > 13000);
	CHECK(material("wood").density == doctest::Approx(650).epsilon(0.05));    // its pores and all
	CHECK(material("wool").density < material("leather").density);
	CHECK(material("bronze").conducts == doctest::Approx(50));                // a substance's own
	CHECK(material("stainless_steel").conducts == doctest::Approx(16));      // a blend's, as it says
}

TEST_CASE("in steel a form is as forms.json has it")
{
	const Json::Value all = forms();
	for (const std::string &id : all.getMemberNames()) {
		CAPTURE(id);
		const Form f = table().form(id, all[id]);
		const Worked w = table().work(f, table().steel());
		CHECK(w.swing == doctest::Approx(1));
		CHECK(w.pace == doctest::Approx(1));
		CHECK(w.harm.total() == doctest::Approx(f.harm.total()));
		CHECK(w.uses == doctest::Approx(500));
	}
}

TEST_CASE("an axe works faster up the ages: stone, copper, iron, bronze, steel, carbide, diamond")
{
	const char *ages[] = { "stone", "flint", "copper", "iron", "bronze", "steel", "tungsten_carbide", "diamond" };
	for (size_t i = 1; i < std::size(ages); i++) {
		CAPTURE(ages[i]);
		CHECK(in("axe", ages[i]).pace > in("axe", ages[i - 1]).pace);
	}
	CHECK(in("shovel", "wood").pace < in("shovel", "bone").pace);
	CHECK(in("axe", "gold").pace < in("axe", "copper").pace);
	CHECK(in("axe", "titanium").pace < 1); // Mohs had it the better edge
}

TEST_CASE("what it weighs is felt: gold swings slow, titanium quick, a set edge as its steel body")
{
	CHECK(in("axe", "steel").mass == doctest::Approx(1.74).epsilon(0.02)); // a real felling axe's
	CHECK(in("axe", "gold").swing > 1.25f);
	CHECK(in("axe", "titanium").swing < 0.92f);
	CHECK(in("axe", "gold").harm.blunt > in("axe", "steel").harm.blunt);
	CHECK(in("axe", "diamond").mass == doctest::Approx(in("axe", "steel").mass));
}

TEST_CASE("nothing light is better for being light: a blow a second, steel beats aluminium, and iron stone")
{
	const auto second = [](const Worked &w) { return w.harm.total() / w.swing; };
	CHECK(second(in("longsword", "aluminium")) < 0.8f * second(in("longsword", "steel")));
	CHECK(second(in("longsword", "titanium")) < second(in("longsword", "steel")));
	CHECK(second(in("longsword", "gold")) < second(in("longsword", "bronze")));
	CHECK(in("axe", "stone").pace < in("axe", "iron").pace);
}

TEST_CASE("obsidian cuts best of what's found, and lasts least of the stones")
{
	CHECK(in("axe", "obsidian").harm.cut > in("axe", "flint").harm.cut);
	CHECK(in("axe", "flint").harm.cut > in("axe", "stone").harm.cut);
	CHECK(in("axe", "obsidian").uses < in("axe", "stone").uses);
	CHECK(in("axe", "obsidian").uses < in("axe", "flint").uses);
	CHECK(in("axe", "flint").uses < in("axe", "bronze").uses);
	CHECK(in("axe", "bronze").uses < in("axe", "steel").uses);
	CHECK(in("axe", "diamond").uses > 1000);
}

TEST_CASE("each age's pick has its rock: bone's chalk, stone's limestone, bronze's granite, steel past them all")
{
	const auto grade = [](const char *m) { return in("pickaxe", m).grade; };
	CHECK(grade("bone") == 1);
	for (const char *m : { "stone", "flint", "copper", "brass", "gold", "silver" }) {
		CAPTURE(m);
		CHECK(grade(m) == 2);
	}
	CHECK(grade("iron") == 3);
	CHECK(grade("bronze") == 3);
	for (const char *m : { "steel", "titanium", "tungsten_carbide", "diamond", "ruby" }) {
		CAPTURE(m);
		CHECK(grade(m) == 4);
	}
	CHECK(gear::rockGrade(10) == 1);  // chalk
	CHECK(gear::rockGrade(85) == 2);  // limestone
	CHECK(gear::rockGrade(180) == 3); // granite
	CHECK(gear::rockGrade(500) == 4);
}

TEST_CASE("a form's only made of what it could be")
{
	CHECK(gear::takes(form("axe"), material("obsidian")));
	CHECK_FALSE(gear::takes(form("pickaxe"), material("obsidian"))); // it would shatter on the first rock
	CHECK_FALSE(gear::takes(form("longsword"), material("flint")));
	CHECK(gear::takes(form("saw"), material("flint")));            // by name, not its group
	CHECK_FALSE(gear::takes(form("saw"), material("stone")));
	CHECK_FALSE(gear::takes(form("axe"), material("wool")));
}

TEST_CASE("a form that isn't whole says why")
{
	const auto refused = [](Json::Value v, const char *why) {
		try {
			table().form("spoon", v);
			FAIL("it was taken");
		} catch (const err::Error &e) {
			CHECK(e.is(gear::errors::BadForm));
			CHECK_MESSAGE(e.detail.find(why) != std::string::npos, e.detail);
		}
	};
	Json::Value spoon = forms()["axe"];
	refused(Json::Value(Json::objectValue), "head");
	spoon["harm"]["sting"] = 1;
	refused(spoon, "sting");
	spoon["harm"].removeMember("sting");
	spoon["takes"].append("cheese");
	refused(spoon, "cheese");
	spoon["takes"] = Json::Value(Json::arrayValue);
	spoon["takes"].append("wood");
	refused(spoon, "steel");
}

// Not a check: the whole table, to read (gear_tests -ts=sheet --no-skip)
TEST_SUITE("sheet" * doctest::skip())
{
	TEST_CASE("every form in every material it takes")
	{
		const Json::Value all = forms();
		for (const std::string &id : all.getMemberNames()) {
			const Form f = table().form(id, all[id]);
			std::printf("\n%-18s %6s %6s %6s %5s %5s %5s %6s %6s %5s\n", id.c_str(), "kg", "swing", "pace", "cut", "prce", "blnt", "uses", "harm/s", "grade");
			for (const Material &m : table().all()) {
				if (!gear::takes(f, m))
					continue;
				const Worked w = table().work(f, m);
				std::printf("  %-16s %6.2f %6.2f %6.2f %5.1f %5.1f %5.1f %6.0f %6.2f %5d\n", m.id.c_str(), w.mass, w.swing, w.pace,
						w.harm.cut, w.harm.pierce, w.harm.blunt, w.uses, w.harm.total() / w.swing, w.grade);
			}
		}
	}
}
