// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include "library/platform/fixed/fixed.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <json/json.h>
#include <array>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

class Environment;
class NodeDefManager;

namespace crops {

/*
	The plants that stand on the quarter grid (sprint 171, crops.json): wild
	grass and flowers, and what's sown. Each grows through its stages, each
	drawn as its own sprite (a plantlike node never placed, only lent its
	tile) at its height; what stage a spot's at is the calendar's (its sown
	time and each stage's days), so the server and every client agree with
	nothing sent but the plot. Read alike by both: the server registers its
	nodes and items and decides drops, the client draws it.
*/
struct Stage
{
	std::string node;     // its sprite: a plantlike block, crops.json's nodes
	u8 height = 0;        // sixteenths over the ground
	float across = 0;     // blocks its sprite's drawn across, past its cell (0: its cell's corner to corner)
	float days = 0;       // how long it stands at this stage before the next (the last: forever)
	content_t content = 0; // node's, once resolved
	std::vector<std::string> variants; // other sprites of the same stage (a sward's individuals), picked by place
	std::vector<content_t> contents;   // node's and each variant's, once resolved
	// The sprite a spot draws, by a number from where it is
	content_t pick(u32 where) const { return contents.empty() ? content : contents[where % contents.size()]; }
};

struct Drop
{
	std::string item;
	u16 count = 1;
	float chance = 1; // of being given at all
	bool ripe = false; // only when it's at its last stage
};

// Where a plant grows wild (sprint 193): the climate it takes (terragen's heat and wet, −1..1, fixed point), the light
// (open sky, shade under trees, or either), a river or lake's bank if it needs one, how often among the rest
// (`weight`, hundredths) and how patchy (0: everywhere it can; 1: in a few drifts)
struct Niche
{
	enum class Light : u8 { Open, Shade, Any };
	terragen::fix heat[2] = { -terragen::ONE, terragen::ONE }, wet[2] = { -terragen::ONE, terragen::ONE };
	Light light = Light::Any;
	bool bank = false;
	u32 weight = 0;
	terragen::fix patch = 0;
	// grows in stands (a wild crop's): where its own noise over STAND blocks passes 1 − stand, it takes most of a
	// node's spots, so a patch of carrots is many carrots; 0: never
	terragen::fix stand = 0;
};

struct Plant
{
	std::string id, name;
	std::string seed;  // the item that sows it ("" : it isn't sown, only found)
	float width = 0.5f; // blocks: its sprite's across
	Niche wild;         // where the generator lays it (weight 0: never)
	// a sward's (sprint 193): which grass it is (its family, one of the table's) and how tall it stands there, short (0),
	// medium (1) or tall (2): one grass, three plants, the generator choosing by the place; −1: not a sward
	int family = -1, stature = -1;
	std::vector<Stage> stages;
	std::vector<Drop> drops;
};

// A plant's `wild` from crops.json: none (never), a weight (anywhere), or its niche; throws saying what's wrong (wild.cpp)
Niche nicheOf(const Json::Value &v, const std::string &plant);

// Value noise, 0..ONE, smooth over `scale` blocks, its own for each seed (wild.cpp)
terragen::fix drift(s32 x, s32 z, u32 seed, s32 scale);

class Crops
{
public:
	// From crops.json; throws std::invalid_argument saying what's wrong
	static Crops boot(const Json::Value &table);
	// The shipped crops.json, read (the share folder's world/)
	static Json::Value shipped();

	// Each stage's node looked up; throws std::invalid_argument naming one that isn't registered
	// (a NodeDefManager: a template, as the common library can't see node definitions)
	template <class Ndef>
	void resolve(const Ndef &ndef)
	{
		for (Plant &p : m_plants)
			for (Stage &s : p.stages)
			{
				if (!ndef.getId(s.node, s.content))
					throw std::invalid_argument(p.id + ": its stage's node " + s.node + " isn't registered");
				s.contents = { s.content };
				for (const std::string &v : s.variants) {
					content_t c;
					if (!ndef.getId(v, c))
						throw std::invalid_argument(p.id + ": its stage's variant " + v + " isn't registered");
					s.contents.push_back(c);
				}
			}
	}

	const std::vector<Plant> &plants() const { return m_plants; }
	// A spot's plant (plot::Spot::plant, from 1); none for an empty spot or one this table doesn't have
	const Plant *of(const plot::Spot &s) const;
	// The spot's plant number of the plant `id`, or of what `item` sows
	std::optional<u8> byId(const std::string &id) const;
	std::optional<u8> sownBy(const std::string &item) const;
	// A ground node's place, as the generator reads it: its climate and light (fixed point), whether it's a bank,
	// where it is on the planet and the world's seed (what drifts are where)
	struct Place
	{
		terragen::fix heat = 0, wet = 0, light = terragen::ONE;
		terragen::fix stature = terragen::HALF; // how tall a sward stands here, 0..1 (lush, low, damp: tall)
		bool bank = false;
		s32 x = 0, z = 0;
		u32 seed = 0;
	};
	// The plants that grow wild here, each by its weight here, summed so far (empty: nothing does). Integers: every
	// machine plants alike (wild.cpp)
	using Here = std::vector<std::pair<u32, u8>>;
	// Which of them: the swards (the carpet), or what stands among it (flowers, herbs, crops, ferns, mushrooms)
	enum class Layer : u8 { Swards, Among };
	Here wildHere(const Place &p, Layer layer) const;
	// One of them, for a roll
	static std::optional<u8> pick(const Here &here, u32 roll);
	// The plant whose stand this is, if any (the first in the table whose stand reaches here)
	std::optional<u8> standHere(const Place &p) const;
	// The same grass at another stature, if it has one
	std::optional<u8> sibling(u8 plant, int stature) const;

	// Game minutes now, on the world's calendar (its day count and the time of day)
	static u32 now(Environment &env);
	// Its stage now (a wild spot's its last)
	int stage(const plot::Spot &s, u32 now) const;
	bool ripe(const plot::Spot &s, u32 now) const;
	// When it reaches its next stage (game minutes); none at its last
	std::optional<u32> next(const plot::Spot &s, u32 now) const;

private:
	std::vector<Plant> m_plants;
	std::vector<std::string> m_families; // the swards' grasses, by family
	std::vector<std::array<u8, 3>> m_statures; // each family's plant at each stature (0: none)
};

} // namespace crops
