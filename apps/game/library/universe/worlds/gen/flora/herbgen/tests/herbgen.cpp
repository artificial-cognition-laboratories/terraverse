// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include "library/platform/error/error.h"
#include "tests/library/check.h"
#include <fstream>
#include <set>

using namespace herbgen;

namespace {

std::vector<Herb> game()
{
	std::ifstream in(HERBS_JSON);
	Json::Value v;
	REQUIRE(Json::parseFromStream(Json::CharReaderBuilder(), in, &v, nullptr));
	return read(v);
}

int opaque(const Image &i)
{
	int n = 0;
	for (size_t p = 3; p < i.rgba.size(); p += 4)
		n += i.rgba[p] != 0;
	return n;
}

} // namespace

TEST_CASE("every herb of the game's paints every stage, its cell wide and its quarters tall, and isn't empty")
{
	for (const Herb &h : game()) {
		CAPTURE(h.id);
		const std::vector<Stage> st = stages(h);
		REQUIRE_FALSE(st.empty());
		for (const Stage &s : st) {
			const Image i = paint(h, s);
			CHECK(i.width == h.width * PIXELS);
			CHECK(i.height == s.height * PIXELS);
			CHECK(i.rgba.size() == (size_t)i.width * i.height * 4);
			CHECK(opaque(i) > 4);
		}
		CHECK(st.back().height == h.height); // grown at its last
		CHECK(opaque(icon(h, Icon::Produce)) > 4);
		CHECK(opaque(icon(h, Icon::Seed)) > 4);
	}
}

TEST_CASE("a herb paints the same pixels every time, and another variant other pixels")
{
	Herb h = game().front();
	const Stage s = stages(h).back();
	CHECK(paint(h, s).rgba == paint(h, s).rgba);
	Herb other = h;
	other.variant = 3;
	CHECK(paint(h, s).rgba != paint(other, s).rgba);
}

TEST_CASE("a herb written reads back the same, and a gene it doesn't know is refused")
{
	for (const Herb &h : game()) {
		const Herb back = readHerb(write(h));
		CHECK(write(back) == write(h));
	}
	Json::Value bad;
	bad["id"] = "weed";
	bad["habit"] = "grass";
	bad["sparkle"] = 1;
	CHECK_THROWS_AS(readHerb(bad), err::Error);
	bad.removeMember("sparkle");
	bad["width"] = 3;
	CHECK_THROWS_AS(readHerb(bad), err::Error);
}

TEST_CASE("the herbs bake into a crop table: a plant each, in order, each stage's sprite a node of it and a picture")
{
	const std::vector<Herb> herbs = game();
	Json::Value crops;
	crops["nodes"]["core:tilled"]["drawtype"] = "plantlike";
	crops["nodes"]["core:spot_grass"]["drawtype"] = "plantlike";
	crops["items"]["core:wheat"]["inventory_image"] = "kept.png";
	const Baked b = bake(herbs, crops);
	REQUIRE(b.crops["plants"].size() == herbs.size());
	CHECK(b.crops["plants"][0]["id"].asString() == herbs[0].id);
	CHECK(b.crops["nodes"].isMember("core:tilled"));     // (what isn't a herb's stays)
	CHECK_FALSE(b.crops["nodes"].isMember("core:spot_grass")); // (the old sprites go)
	CHECK(b.crops["items"]["core:wheat"]["inventory_image"].asString() == "kept.png");
	std::set<std::string> files;
	for (const auto &[file, image] : b.images)
		CHECK(files.insert(file).second);
	for (const Json::Value &p : b.crops["plants"])
		for (const Json::Value &s : p["stages"]) {
			REQUIRE(b.crops["nodes"].isMember(s["node"].asString()));
			CHECK(files.count(b.crops["nodes"][s["node"].asString()]["tiles"][0].asString()));
		}
	for (const std::string &name : b.crops["items"].getMemberNames())
		if (name != "core:wheat")
			CHECK(files.count(b.crops["items"][name]["inventory_image"].asString()));
}
