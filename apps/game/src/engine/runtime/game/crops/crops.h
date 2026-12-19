// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <json/json.h>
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
	float days = 0;       // how long it stands at this stage before the next (the last: forever)
	content_t content = 0; // node's, once resolved
};

struct Drop
{
	std::string item;
	u16 count = 1;
	float chance = 1; // of being given at all
	bool ripe = false; // only when it's at its last stage
};

struct Plant
{
	std::string id, name;
	std::string seed;  // the item that sows it ("" : it isn't sown, only found)
	float width = 0.5f; // blocks: its sprite's across
	float wild = 0;     // how often the generator lays it where grass grows (a weight; 0: never)
	std::vector<Stage> stages;
	std::vector<Drop> drops;
};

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
				if (!ndef.getId(s.node, s.content))
					throw std::invalid_argument(p.id + ": its stage's node " + s.node + " isn't registered");
	}

	const std::vector<Plant> &plants() const { return m_plants; }
	// A spot's plant (plot::Spot::plant, from 1); none for an empty spot or one this table doesn't have
	const Plant *of(const plot::Spot &s) const;
	// The spot's plant number of the plant `id`, or of what `item` sows
	std::optional<u8> byId(const std::string &id) const;
	std::optional<u8> sownBy(const std::string &item) const;
	// A wild plant, by the weights, for a roll; none if nothing grows wild
	std::optional<u8> wild(u32 roll) const;

	// Game minutes now, on the world's calendar (its day count and the time of day)
	static u32 now(Environment &env);
	// Its stage now (a wild spot's its last)
	int stage(const plot::Spot &s, u32 now) const;
	bool ripe(const plot::Spot &s, u32 now) const;
	// When it reaches its next stage (game minutes); none at its last
	std::optional<u32> next(const plot::Spot &s, u32 now) const;

private:
	std::vector<Plant> m_plants;
	std::vector<std::pair<u32, u8>> m_wild; // each wild plant's weight, summed so far (hundredths, whole: every machine alike)
};

} // namespace crops
