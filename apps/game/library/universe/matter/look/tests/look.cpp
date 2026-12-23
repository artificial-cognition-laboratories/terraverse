// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/look.h"
#include "tests/library/check.h"
#include <algorithm>
#include <array>

namespace {

const look::Catalogue &catalogue()
{
	static const look::Catalogue c = look::Catalogue::load(MATTER_DATA);
	return c;
}

// How bright a tile is on average, 0..255
float brightness(const look::Tile &t)
{
	double sum = 0;
	for (size_t i = 0; i < t.rgba.size(); i += 4)
		sum += 0.299 * t.rgba[i] + 0.587 * t.rgba[i + 1] + 0.114 * t.rgba[i + 2];
	return (float)(sum / (t.rgba.size() / 4));
}

// How many of a tile's pixels are near a colour
int near(const look::Tile &t, uint32_t colour, int within)
{
	int n = 0;
	const int r = colour >> 16 & 255, g = colour >> 8 & 255, b = colour & 255;
	for (size_t i = 0; i < t.rgba.size(); i += 4)
		n += std::abs(t.rgba[i] - r) + std::abs(t.rgba[i + 1] - g) + std::abs(t.rgba[i + 2] - b) < within;
	return n;
}

} // namespace

TEST_CASE("every rock and material in the tables loads, and paints")
{
	const look::Catalogue &c = catalogue();
	CHECK(c.find("granite"));
	CHECK(c.find("diamond_ore"));
	for (const auto &e : c.entries()) {
		const look::Tile t = look::paint(e.material, {}, 1);
		CHECK(t.size == 16);
		CHECK(t.rgba.size() == 16 * 16 * 4);
	}
}

TEST_CASE("a tile is the same each time, and another seed is another tile")
{
	const look::Material &granite = catalogue().find("granite")->material;
	CHECK(look::paint(granite, {}, 7).rgba == look::paint(granite, {}, 7).rgba);
	CHECK(look::paint(granite, {}, 7).rgba != look::paint(granite, {}, 8).rgba);
}

TEST_CASE("a material looks like what it's made of")
{
	const look::Catalogue &c = catalogue();
	// dark minerals make a dark rock, light ones a light rock
	CHECK(brightness(look::paint(c.find("basalt")->material, {}, 1)) + 40
			< brightness(look::paint(c.find("limestone")->material, {}, 1)));
	// the same rock with gold through it has gold-coloured pixels, and without it none
	const look::Tile gold = look::paint(c.find("gold_ore")->material, { .size = 32 }, 3);
	const look::Tile plain = look::paint(c.find("quartzite")->material, { .size = 32 }, 3);
	CHECK(near(gold, 0xd4af37, 90) > near(plain, 0xd4af37, 90));
}

TEST_CASE("any grade shows, and a richer one shows more")
{
	look::Material ore = catalogue().find("diamond_ore")->material;
	const look::Mineral magnetite = *catalogue().mineral("magnetite");
	ore.inclusions = { { .mineral = magnetite, .share = 0.0005f, .size = 20 } };
	const look::Tile lean = look::paint(ore, { .size = 32 }, 5);
	ore.inclusions[0].share = 0.1f;
	const look::Tile rich = look::paint(ore, { .size = 32 }, 5);
	const look::Tile none = look::paint(catalogue().find("kimberlite")->material, { .size = 32 }, 5);
	CHECK(brightness(lean) < brightness(none));
	CHECK(brightness(rich) < brightness(lean));
}

TEST_CASE("names read both ways")
{
	for (int i = 0; i <= (int)look::Habit::Speck; i++)
		CHECK(look::habitOf(look::name((look::Habit)i)) == (look::Habit)i);
	CHECK(!look::fabricOf("lumpy"));
}

TEST_CASE("every cover loads and paints: its top covers about its density, its side no further than it reaches")
{
	const look::Catalogue &c = catalogue();
	REQUIRE(c.findCover("grass"));
	for (const look::Cover &k : c.covers()) {
		CAPTURE(k.id);
		const look::CoverTiles t = look::cover(k, {}, 1);
		const int side = 16 * look::SPAN;
		REQUIRE(t.top.size == side);
		int on = 0, past = 0;
		for (int p = 0; p < side * side; p++) {
			on += t.top.rgba[p * 4 + 3] > 0;
			// a side's pixel under its block's reach is bare
			const int down = (p / side) % 16;
			past += t.side.rgba[p * 4 + 3] > 0 && down > k.reach * 16 * 1.4f + 1;
		}
		const float share = (float)on / (side * side);
		CHECK(share > k.density * 0.4f);
		CHECK(share <= std::min(1.f, k.density * 1.6f + 0.05f));
		CHECK(past == 0);
	}
}

TEST_CASE("a cover's colour is its matter's: grass is green, snow is white")
{
	const look::Catalogue &c = catalogue();
	const auto mean = [](const look::Tile &t) {
		double r = 0, g = 0, b = 0, n = 0;
		for (size_t i = 0; i < t.rgba.size(); i += 4)
			if (t.rgba[i + 3]) {
				r += t.rgba[i];
				g += t.rgba[i + 1];
				b += t.rgba[i + 2];
				n++;
			}
		return std::array<double, 3>{ r / n, g / n, b / n };
	};
	const auto grass = mean(look::cover(*c.findCover("grass"), {}, 1).top);
	CHECK(grass[1] > grass[0] + 15);
	CHECK(grass[1] > grass[2] + 15);
	const auto snow = mean(look::cover(*c.findCover("snow"), {}, 1).top);
	CHECK(snow[0] > 200);
	CHECK(snow[2] > 200);
}
