// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "library/universe/space/system/system.h"
#include "src/client/app/shell/bridge/system.h"
#include <cmath>
#include <stdexcept>

using terragen::System;
using terragen::SystemSpec;

/*
	The system (terragen/system.h): the home system is one that can exist;
	its orbits are Kepler's, with the periods ours have (an Earth's year, a
	Moon's month); a moon goes round its planet, not the star.
*/
namespace {

double length(const System::Vec &v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
System::Vec minus(const System::Vec &a, const System::Vec &b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }

size_t find(const System &s, const char *id)
{
	for (size_t i = 0; i < s.spec().bodies.size(); i++)
		if (s.spec().bodies[i].id == id)
			return i;
	throw std::logic_error(std::string("no body ") + id);
}

} // namespace

TEST_CASE("System: the home system is ours")
{
	const System s(SystemSpec::home());
	const size_t earth = find(s, "earth"), moon = find(s, "moon");
	CHECK_MESSAGE(s.playable() == earth, "the playable body is ", s.playable(), ", not Earth");
	CHECK_MESSAGE(std::abs(s.period(earth) - 365.25) < 1, "Earth's year is ", s.period(earth), " days");
	CHECK_MESSAGE(std::abs(s.period(moon) - 27.3) < 1.5, "the Moon's month is ", s.period(moon), " days");
	CHECK_MESSAGE(std::abs(s.radius(earth) - 6371) < 200, "Earth's radius is ", s.radius(earth), " km");
	const double au = length(s.position(earth, 0)) / 149597870.7;
	CHECK_MESSAGE((au > 0.98 && au < 1.02), "Earth is ", au, " AU out");
}

TEST_CASE("System: orbits close after a period")
{
	const System s(SystemSpec::home());
	for (size_t i = 0; i < s.spec().bodies.size(); i++) {
		if (s.spec().bodies[i].causes.parent >= 0)
			continue;
		// (its balance point with its moons: it swings round that as they go)
		const System::Vec a = s.balance(i, 10), b = s.balance(i, 10 + s.period(i));
		const double off = length(minus(a, b)) / length(a);
		CHECK_MESSAGE(off < 1e-6, s.spec().bodies[i].id, " is ", off, " of its distance off after a year");
	}
}

TEST_CASE("System: moons go round their planet")
{
	const System s(SystemSpec::home());
	for (size_t i = 0; i < s.spec().bodies.size(); i++) {
		const int32_t parent = s.spec().bodies[i].causes.parent;
		if (parent < 0)
			continue;
		for (double day : { 0.0, 3.0, 40.0 }) {
			const double d = length(minus(s.position(i, day), s.position((size_t)parent, day))) / s.radius((size_t)parent);
			const double a = s.spec().bodies[i].causes.orbit / 65536.0, e = s.spec().bodies[i].causes.eccentricity / 65536.0;
			CHECK_MESSAGE((d >= a * (1 - e) - 1e-6 && d <= a * (1 + e) + 1e-6), s.spec().bodies[i].id, " is ", d,
					" radii from its planet (orbit ", a, ")");
		}
	}
}

TEST_CASE("System: one playable body is required")
{
	SystemSpec none = SystemSpec::home();
	for (auto &b : none.bodies)
		b.playable = false;
	bool refused = false;
	try {
		System s(none);
	} catch (const std::invalid_argument &) {
		refused = true;
	}
	CHECK_MESSAGE(refused, "a system with no playable body was taken");
}

// The page holds no system of its own: its draft is the engine's
// (shell::systemJson), and sent back as causes (`system.preview`, as
// ui/src/system/model.ts causes() does) it's the same bodies, the same cards.
TEST_CASE("System: the page's system is the engine's")
{
	const SystemSpec home = SystemSpec::home();
	const Json::Value page = shell::systemJson(home);
	REQUIRE(page["bodies"].size() == home.bodies.size());
	Json::Value request;
	request["star"] = page["star"];
	request["starMass"] = page["starMass"];
	request["metallicity"] = page["metallicity"];
	request["age"] = page["age"];
	request["activity"] = page["activity"];
	request["companion"] = page["companion"];
	request["bodies"] = Json::Value(Json::arrayValue);
	for (const Json::Value &b : page["bodies"]) {
		Json::Value c;
		for (const char *field : { "id", "parent", "orbit", "eccentricity", "formed", "volatiles", "day", "life", "spin" })
			c[field] = b[field];
		c["mass"] = std::pow(10.0, b["mass"].asDouble());
		request["bodies"].append(c);
	}
	const Json::Value cards = shell::systemPreview(request);
	const System system(home);
	REQUIRE(cards.size() == system.cards().size());
	for (Json::ArrayIndex i = 0; i < cards.size(); i++) {
		CHECK(cards[i]["id"].asString() == home.bodies[i].id);
		CHECK(cards[i]["kind"].asString() == terragen::KIND_NAMES[(int)system.cards()[i].kind]);
		CHECK(std::fabs(cards[i]["radius"].asDouble() - (double)system.cards()[i].radius / terragen::ONE) < 1e-3);
	}
}
