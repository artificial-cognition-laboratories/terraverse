// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include "library/universe/worlds/gen/flora/herbgen/src/habits.h"
#include "library/universe/worlds/gen/flora/herbgen/src/parts.h"
#include <algorithm>
#include <cmath>

// A herb's stages, each painted, and its produce and seed as pictures
namespace herbgen {

using namespace detail;

namespace {

// How a habit lives: what its stages are made from
enum class Life : uint8_t { Wild, Crop, Fungus, Woody };
// indexed by Habit
constexpr Life LIVES[] = { Life::Wild, Life::Wild, Life::Crop, Life::Crop, Life::Crop, Life::Crop, Life::Wild, Life::Crop,
	Life::Crop, Life::Fungus, Life::Wild, Life::Wild, Life::Wild, Life::Woody, Life::Wild, Life::Wild };
static_assert(sizeof LIVES / sizeof *LIVES == (size_t)Habit::Sward + 1);

// How a habit's sprite stands, indexed by Habit: quarters past its cell, degrees it splays
constexpr struct { int past, splay; } STANDS[] = { { 1, 18 }, { 1, 5 }, { 0, 0 }, { 1, 20 }, { 0, 0 }, { 0, 0 }, { 2, 24 }, { 0, 0 },
	{ 1, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 1, 14 } };
static_assert(sizeof STANDS / sizeof *STANDS == (size_t)Habit::Sward + 1);

constexpr const char *PHASES[] = { "sprout", "leafy", "bud", "flower", "fruit", "ripe", "grown" };

uint64_t seedOf(const Herb &h)
{
	return hash(h.id) ^ ((uint64_t)h.variant + 1) * 0x9e3779b97f4a7c15ull;
}

} // namespace

const char *phaseName(Phase p)
{
	return PHASES[(size_t)p];
}

std::vector<Stage> stages(const Herb &h)
{
	std::vector<Stage> out;
	const auto add = [&](Phase p, float grow) {
		out.push_back({ .phase = p, .height = std::max(1, (int)std::ceil(h.height * grow - 0.01f)), .grow = grow });
	};
	const bool blooms = h.bloom != Bloom::None, ears = h.ear != Ear::None, fruits = h.fruit != Fruit::None, roots = h.root != Root::None;
	switch (LIVES[(size_t)h.habit]) {
	case Life::Wild:
		add(Phase::Sprout, 0.5f);
		add(Phase::Grown, 1);
		if (blooms || ears)
			add(Phase::Flower, 1);
		break;
	case Life::Crop:
		add(Phase::Sprout, 0.3f);
		add(Phase::Leafy, 0.65f);
		if (blooms && !ears)
			add(Phase::Bud, 0.9f);
		if (blooms || ears)
			add(Phase::Flower, 1);
		if (fruits)
			add(Phase::Fruit, 1);
		if (fruits || roots || ears)
			add(Phase::Ripe, 1);
		if (!blooms && !ears && !fruits && !roots)
			add(Phase::Grown, 1);
		break;
	case Life::Fungus:
		add(Phase::Sprout, 0.45f);
		add(Phase::Grown, 1);
		break;
	case Life::Woody:
		add(Phase::Sprout, 0.35f);
		add(Phase::Grown, 1);
		break;
	}
	return out;
}

Stand standOf(const Herb &h)
{
	const auto &s = STANDS[(size_t)h.habit];
	return { .across = std::min(4, h.width + s.past), .splay = s.splay }; // (a whole block's sprite is as wide as one gets)
}

Image paint(const Herb &h, const Stage &s)
{
	const int w = standOf(h).across * PIXELS, tall = s.height * PIXELS;
	Canvas c(w, tall);
	Rng rng(seedOf(h));
	const float grown = (float)h.height * PIXELS * s.grow;
	Sketch k{ .c = c, .h = h, .s = s, .rng = rng, .cx = w / 2.f, .top = std::clamp(grown - 1, 2.f, tall - 1.f),
		.half = w / 2.f * (0.35f + 0.65f * h.spread) - 0.5f };
	const bool seedling = s.phase == Phase::Sprout && LIVES[(size_t)h.habit] == Life::Crop && h.habit != Habit::Cereal;
	(seedling ? detail::seedling : painterOf(h.habit))(k);
	return c.finish(seedOf(h));
}

Image icon(const Herb &h, Icon which)
{
	Canvas c(16, 16);
	Rng rng(seedOf(h) + 7);
	const uint32_t leaf = h.green;
	if (which == Icon::Seed) {
		const uint32_t seed = colour::mix(h.ear != Ear::None ? h.grain : h.dry, 0x8a6a40, 0.35f);
		for (int i = 0; i < 9; i++) { // a little heap of them
			const float x = rng.range(3.5f, 12.5f), y = 2 + (5 - std::abs(x - 8)) * rng.range(0.3f, 1.f);
			c.ellipse(x, y, 1.8f, 1.3f, Part::Grain, colour::scale(seed, rng.range(0.85f, 1.15f)));
		}
		return c.finish(seedOf(h));
	}
	const auto greens = [&](float x, float y) {
		for (int i = -1; i <= 1; i++)
			c.line(x, y, x + i * 2.5f, y + 4, 1, 1, Part::Leaf, colour::scale(leaf, 1 + i * 0.08f));
	};
	if (h.habit == Habit::Mushroom)
		parts::mushroom(c, h, 8, 6, 5, rng);
	else if (h.root == Root::Taper) {
		c.line(10, 11, 4, 2, 4, 1, Part::Root, h.rootColour);
		greens(10, 11);
	} else if (h.root == Root::Globe || h.root == Root::Bulb) {
		c.ellipse(8, 6, 4.5f, h.root == Root::Bulb ? 5 : 4.5f, Part::Root, h.rootColour);
		c.line(8, 1, 8, 2, 1, 1, Part::Root, colour::scale(h.rootColour, 0.8f));
		greens(8, 10);
	} else if (h.root == Root::Tuber) {
		c.ellipse(8, 7, 5.5f, 4, Part::Root, h.rootColour);
		for (int i = 0; i < 3; i++)
			c.plot((int)rng.range(5, 11), (int)rng.range(5, 9), Part::Eye, colour::scale(h.rootColour, 0.7f));
	} else if (h.fruit == Fruit::Round || h.fruit == Fruit::Gourd) {
		c.ellipse(8, 7, h.fruit == Fruit::Gourd ? 6.5f : 5, 5, Part::Fruit, h.habit == Habit::Rosette ? colour::mix(h.green, 0xe0f0c0, 0.3f) : h.fruitColour);
		c.line(8, 11, 9, 14, 1.5f, 1, Part::Stem, h.stem);
	} else if (h.fruit == Fruit::Long || h.fruit == Fruit::Cob || h.fruit == Fruit::Pod) {
		c.line(5, 3, 11, 12, h.fruit == Fruit::Pod ? 3 : 5, h.fruit == Fruit::Pod ? 2 : 3, Part::Fruit, h.fruit == Fruit::Cob ? 0xe8c040 : h.fruitColour);
		c.line(11, 12, 12, 14, 1, 1, Part::Stem, h.fruit == Fruit::Cob ? leaf : h.stem);
	} else if (h.fruit == Fruit::Berry) {
		for (int i = 0; i < 3; i++)
			c.disc(5.5f + i * 2.5f, 5 + (i & 1) * 3, 2.2f, Part::Fruit, colour::scale(h.fruitColour, 0.9f + i * 0.08f));
	} else if (h.ear != Ear::None) {
		for (int i = -1; i <= 1; i++) {
			c.line(8, 1, 8 + i * 2, 8, 1, 1, Part::Stem, colour::mix(h.green, h.grain, 0.7f));
			parts::ear(c, h, 8 + i * 2, 8, 7, i * 0.25f, true, rng);
		}
	} else if (h.bloom != Bloom::None) {
		c.line(8, 0, 8, 8, 1, 1, Part::Stem, h.stem);
		c.leaf(Leaf::Oval, 8, 3, 0.9f, 4, 0.7f, leaf);
		parts::bloom(c, h, 8, 9, 3.5f, true);
	} else
		c.leaf(h.leaf == Leaf::Blade || h.leaf == Leaf::Needle ? Leaf::Oval : h.leaf, 8, 1, 0.3f, 13, 0.7f, leaf);
	return c.finish(seedOf(h));
}

} // namespace herbgen
