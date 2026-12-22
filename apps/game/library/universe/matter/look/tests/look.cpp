// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/matter/look/look.h"
#include "tests/library/check.h"
#include <algorithm>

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
