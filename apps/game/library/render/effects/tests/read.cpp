// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/library/check.h"
#include "library/render/effects/effects.h"
#include "library/render/effects/errors.gen.h"
#include "library/platform/error/error.h"
#include <json/json.h>
#include <fstream>
#include <sstream>

using namespace effects;

namespace {

Json::Value parsed(const std::string &text)
{
	Json::Value v;
	std::istringstream in(text);
	in >> v;
	return v;
}

// The reason a def is refused, or "" for one that's read
std::string refused(const std::string &text)
{
	try {
		read::effect(parsed(text), "test");
		return "";
	} catch (const err::Error &e) {
		CHECK(e.is(errors::BadDef));
		return e.detail;
	}
}

} // namespace

TEST_CASE("an effect is read with its defaults filled")
{
	const EffectDef d = read::effect(parsed(R"({"name": "puff", "emitters": [{"burst": 10, "colour": "#ff0000",
		"speed": [1, 2], "angle": 90, "forces": {"gravity": 3}}]})"), "test");
	CHECK(d.name == "puff");
	CHECK(d.life == 1);
	REQUIRE(d.emitters.size() == 1);
	const EmitterDef &e = d.emitters[0];
	CHECK(e.burst == 10);
	CHECK(e.speed.least == 1);
	CHECK(e.speed.most == 2);
	CHECK(e.angle == doctest::Approx(1.5708f));
	CHECK(e.colour[0].rgb.X == doctest::Approx(1));
	CHECK(e.colour[0].rgb.Y == 0);
	CHECK(e.forces.gravity == 3);
	CHECK(e.blend == Blend::Glow);
}

TEST_CASE("a bad effect is refused, saying where and why")
{
	CHECK(refused(R"({"name": "x", "emitters": [{"burst": 1, "colour": "red"}]})").find("#rrggbb") != std::string::npos);
	CHECK(refused(R"({"name": "x", "emitters": [{"burst": 1, "sped": 2}]})").find("\"sped\"") != std::string::npos);
	CHECK(refused(R"({"name": "x", "emitters": [{"rate": 0}]})").find("emits nothing") != std::string::npos);
	CHECK(refused(R"({"name": "x", "emitters": [{"burst": 1, "shape": "cube"}]})").find("one of") != std::string::npos);
	CHECK(refused(R"({"name": "x", "emitters": [{"burst": 1, "grow": [[0.5, 1], [0.2, 0]]}]})").find("in order") != std::string::npos);
	CHECK(refused(R"({"name": "x", "emitters": [{"burst": 1, "speed": [3, 1]}]})").find("below") != std::string::npos);
	CHECK(refused(R"({"name": "x", "emitters": []})").find("at least one") != std::string::npos);
	CHECK(refused(R"({"emitters": [{"burst": 1}]})").find("name") != std::string::npos);
	CHECK(refused(R"({"name": "x", "emitters": [{"burst": 1, "forces": {"wind": 1}}]})").find("forces") != std::string::npos);
}

TEST_CASE("an effect written and read again is the same")
{
	const std::string text = R"({"effects": [{"name": "a", "life": 2, "loop": true, "emitters": [{"shape": "cone",
		"angle": 30, "rate": 100, "speed": [1, 3], "colour": [[0, "#ffffff"], [1, "#203040"]], "emission": [[0, 4], [1, 0]],
		"blend": "solid", "forces": {"drag": 2, "churnSize": 0.5}, "collide": "bounce", "bounce": 0.5}]}]})";
	const std::vector<EffectDef> once = read::file(text, "test");
	const std::vector<EffectDef> twice = read::file(read::file(once), "test again");
	REQUIRE(twice.size() == 1);
	const EmitterDef &a = once[0].emitters[0], &b = twice[0].emitters[0];
	CHECK(twice[0].loop);
	CHECK(b.shape == Shape::Cone);
	CHECK(b.angle == doctest::Approx(a.angle));
	CHECK(b.colour[1].rgb.Z == doctest::Approx(a.colour[1].rgb.Z).epsilon(0.01));
	CHECK(b.emission[0].value == 4);
	CHECK(b.blend == Blend::Solid);
	CHECK(b.forces.churn_size == 0.5f);
	CHECK(b.collide == Collide::Bounce);
	CHECK(b.bounce == 0.5f);
}

TEST_CASE("an effect named twice in a file is refused")
{
	CHECK_THROWS_AS(read::file(R"({"effects": [{"name": "a", "emitters": [{"burst": 1}]},
		{"name": "a", "emitters": [{"burst": 1}]}]})", "test"), err::Error);
}

TEST_CASE("the lab's reference effects are read")
{
	std::ifstream in(EFFECTS_LAB);
	REQUIRE(in);
	std::stringstream text;
	text << in.rdbuf();
	const std::vector<EffectDef> defs = read::file(text.str(), EFFECTS_LAB);
	CHECK(defs.size() >= 4);
}
