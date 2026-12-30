// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What armour's like, each construction in each material (sprint 205): held to what's known of the real thing.
#include "library/platform/error/error.h"
#include "library/universe/matter/gear/errors.gen.h"
#include "library/universe/matter/gear/gear.h"
#include "library/vendors/doctest/doctest.h"
#include <json/json.h>
#include <cstdio>
#include <fstream>
#include <numeric>

using gear::Armour;
using gear::Construction;
using gear::Material;
using gear::Materials;
using gear::Slot;

namespace {

const Materials &table()
{
	static const Materials t = Materials::load(MATTER_DATA);
	return t;
}

const Json::Value &constructions()
{
	static const Json::Value all = [] {
		std::ifstream in(ARMOUR_DATA);
		Json::Value v;
		REQUIRE(Json::parseFromStream(Json::CharReaderBuilder(), in, &v, nullptr));
		return v["constructions"];
	}();
	return all;
}

Armour chest(const char *c, const char *m)
{
	const Material *of = table().find(m);
	REQUIRE_MESSAGE(of, m);
	return table().piece(table().construction(c, constructions()[c]), *of, Slot::Chest);
}

float suit(const char *c, const char *m) { return chest(c, m).mass / gear::SHARES[(size_t)Slot::Chest]; }

} // namespace

TEST_CASE("a suit's pieces are the whole of it, and it's as the table says in what it's measured in")
{
	CHECK(std::accumulate(gear::SHARES.begin(), gear::SHARES.end(), 0.f) == doctest::Approx(1));
	for (const std::string &id : constructions().getMemberNames()) {
		CAPTURE(id);
		const Construction c = table().construction(id, constructions()[id]);
		const Armour a = table().piece(c, *table().find(c.measured), Slot::Head);
		CHECK(a.stops.cut == doctest::Approx(c.stops.cut));
		CHECK(a.stops.pierce == doctest::Approx(c.stops.pierce));
		CHECK(a.stops.blunt == doctest::Approx(c.stops.blunt));
		CHECK(a.uses == doctest::Approx(c.uses));
	}
}

TEST_CASE("the base set's 49 suits")
{
	size_t suits = 0;
	for (const std::string &id : constructions().getMemberNames())
		for (const Material &m : table().all())
			suits += gear::takes(table().construction(id, constructions()[id]), m);
	CHECK(suits == 49);
}

TEST_CASE("mail turns a sword and not a mace; plate turns both, and weighs more")
{
	const Armour mail = chest("mail", "steel"), plate = chest("plate", "steel");
	CHECK(mail.stops.cut > 0.7f);
	CHECK(mail.stops.blunt < 0.3f);
	CHECK(plate.stops.blunt > 1.5f * mail.stops.blunt);
	CHECK(plate.stops.pierce > mail.stops.pierce);
	CHECK(plate.mass > mail.mass);
}

TEST_CASE("they weigh what they weighed, and it's felt")
{
	CHECK(suit("plate", "steel") > 18);
	CHECK(suit("plate", "steel") < 25);
	CHECK(suit("mail", "iron") > 12);
	CHECK(suit("mail", "iron") < 18);
	CHECK(suit("padded", "linen") < 8);
	CHECK(gear::pace(0) == doctest::Approx(1));
	CHECK(gear::pace(suit("plate", "steel")) < 0.88f);
	CHECK(gear::pace(suit("plate", "steel")) > 0.8f);
	CHECK(gear::pace(suit("plate", "gold")) < 0.75f);
	CHECK(gear::pace(suit("plate", "titanium")) > gear::pace(suit("plate", "steel")) + 0.03f);
	CHECK(gear::pace(suit("leather", "leather")) > 0.93f);
}

TEST_CASE("plate up the ages: gold for show, copper, iron, bronze, steel; titanium near it at two thirds the weight")
{
	const char *ages[] = { "gold", "copper", "iron", "bronze", "steel" };
	for (size_t i = 1; i < std::size(ages); i++) {
		CAPTURE(ages[i]);
		CHECK(chest("plate", ages[i]).stops.cut > chest("plate", ages[i - 1]).stops.cut);
		CHECK(chest("plate", ages[i]).uses > chest("plate", ages[i - 1]).uses);
	}
	CHECK(chest("plate", "titanium").stops.cut < chest("plate", "steel").stops.cut);
	CHECK(chest("plate", "titanium").mass < 0.7f * chest("plate", "steel").mass);
	CHECK(chest("plate", "gold").stops.blunt > chest("plate", "steel").stops.blunt);
}

TEST_CASE("each has its place: silk catches an arrow, a gem an edge, ceramic a bullet, wool the cold")
{
	CHECK(chest("padded", "silk").stops.pierce > chest("padded", "linen").stops.pierce);
	CHECK(chest("scale", "diamond").stops.cut > chest("scale", "steel").stops.cut);
	CHECK(chest("scale", "diamond").mass == doctest::Approx(chest("scale", "steel").mass));
	CHECK(chest("scale", "diamond").stops.blunt < chest("plate", "steel").stops.blunt);
	CHECK(chest("scale", "wood").stops.cut > chest("leather", "leather").stops.cut);
	CHECK(chest("modern", "ceramic").stops.pierce > chest("modern", "aramid").stops.pierce);
	CHECK(chest("modern", "ceramic").uses < chest("modern", "aramid").uses);
	CHECK(chest("padded", "wool").warmth > chest("padded", "linen").warmth);
	CHECK(chest("leather", "fur").warmth > 2 * chest("leather", "leather").warmth);
}

TEST_CASE("a construction that isn't whole says why")
{
	const auto refused = [](const Json::Value &v, const char *why) {
		try {
			table().construction("barrel", v);
			FAIL("it was taken");
		} catch (const err::Error &e) {
			CHECK(e.is(gear::errors::BadConstruction));
			CHECK_MESSAGE(e.detail.find(why) != std::string::npos, e.detail);
		}
	};
	Json::Value barrel = constructions()["plate"];
	barrel["measured"] = "linen";
	refused(barrel, "linen");
	barrel["measured"] = "steel";
	barrel["stops"]["cut"] = 1;
	refused(barrel, "under 1");
	barrel["stops"]["cut"] = 0.5;
	barrel.removeMember("litres");
	refused(barrel, "litres");
}

// Not a check: the whole table, to read (gear_tests -ts=sheet --no-skip)
TEST_SUITE("sheet" * doctest::skip())
{
	TEST_CASE("every construction in every material it takes")
	{
		for (const std::string &id : constructions().getMemberNames()) {
			const Construction c = table().construction(id, constructions()[id]);
			std::printf("\n%-18s %6s %6s %5s %5s %5s %6s %6s\n", id.c_str(), "kg", "pace", "cut", "prce", "blnt", "uses", "clo");
			for (const Material &m : table().all()) {
				if (!gear::takes(c, m))
					continue;
				const Armour a = table().piece(c, m, Slot::Chest);
				const float kg = a.mass / gear::SHARES[(size_t)Slot::Chest];
				std::printf("  %-16s %6.1f %6.2f %5.2f %5.2f %5.2f %6.0f %6.2f\n", m.id.c_str(), kg, gear::pace(kg),
						a.stops.cut, a.stops.pierce, a.stops.blunt, a.uses, a.warmth);
			}
		}
	}
}
