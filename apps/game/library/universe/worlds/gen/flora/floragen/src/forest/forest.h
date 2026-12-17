// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/src/derive/voxels.h"
#include "library/universe/worlds/gen/flora/floragen/src/genes/species.h"
#include <array>
#include <map>
#include <memory>
#include <future>
#include <mutex>
#include <shared_mutex>
#include <unordered_map>

/*
	A world's flora as the generator plants it (sprint 113): its lineages,
	which of them stands at a spot, and the plants they grow there.

	Which: of the lineages that live at a site, one drawn (sprint 140; the
	best scorer once always won, so a wood was one plant), each weighed by
	how well it does there (how near its full height the site lets it
	grow), to the fourth, times how strongly its stands hold that ground:
	a region where it's common, and clumps of it within. So a wood is many
	species, some commoner, some in clumps, and the fittest still win
	where the site's harsh (a few fit at all).

	Grown plants are kept: the same lineage at much the same site grows one
	of a few individuals, each placed turned and mirrored as its spot rolls.
	Thread-safe (the generator's threads share it).
*/
namespace flora {

class Forest
{
public:
	// A world's forest: its species (sprint 176), each and its kin homed on its planet as `world_seed` rolls
	Forest(uint32_t world_seed, const Table &species);

	const std::vector<Lineage> &all() const { return m_lineages; }
	/*
		A wood's layers (sprint 140), by a lineage's height where it does best: the canopy (over 10 blocks) and the
		trees under it, at the generator's tree spots; shrubs and herbs between them. Each layer's chosen apart, by
		the light that reaches it (Site::light). And the sward (sprint 170): the grasses, the ground's own stand under
		all of them, chosen apart (terra::sward), never by height.
	*/
	enum class Layer { Canopy, Understory, Shrub, Herb, Sward, Count };
	// A plant's layer by its height (never the sward: a grass's is its preset's, Lineage::preset)
	static Layer layerOf(fix height);
	// The lineage of that layer at a spot (its place on the planet, a unit vector; block x, z on its land; its roll),
	// or −1: none lives there.
	struct Spot
	{
		std::array<fix, 3> where;
		int32_t x, z;
		uint32_t roll;
	};
	int choose(Layer layer, const Site &site, const Spot &spot) const;
	/*
		What choose draws from, as shares: the lineages of a layer that hold a spot, each its chance of being the one
		drawn there (summing to 1; none where none lives). How a place looks from afar, where one cell is many spots:
		`clumps` false where they're finer than it's seen at (a clump's field averages away, the same for every
		lineage). The few holding most of it (MIXED), the rest let go.
	*/
	struct Share
	{
		int lineage;
		float share;
	};
	static constexpr size_t MIXED = 6;
	std::vector<Share> mix(Layer layer, const Site &site, const Spot &spot, bool clumps) const;
	// a layer's clumps, blocks across: the finest its mix of lineages varies by
	static int32_t clumpOf(Layer layer);
	/*
		A plant's id: its lineage, its site rounded (plants for sites that
		round the same are the same plants, grown from the rounded site, so
		they never depend on which came first) and which of a few
		individuals it is, by the roll. 31 bits: what the world stores of a
		small plant, and the client grows it from (flora::Sprig).
	*/
	static uint32_t idOf(int lineage, const Site &site, uint32_t roll);
	static int lineageOf(uint32_t id) { return (int)(id >> LINEAGE_SHIFT); }
	static Site siteOf(uint32_t id);
	// The plant of that id as the map holds it (its graph and wood, never its voxels: the
	// generator's, sprint 141), kept; or its graph alone (they share it).
	std::shared_ptr<const Grown> grown(uint32_t id) const;
	std::shared_ptr<const Graph> graph(uint32_t id) const;
	Traits traitsOf(uint32_t id) const;
	// few individuals of each species, so the same plant beside itself is rare
	static constexpr uint32_t INDIVIDUALS = 2;
	static constexpr int INDIVIDUAL_BITS = 1;
	static constexpr int LINEAGE_SHIFT = 19; // (the site's 18 bits and the individual's 1 under it: 4 096 lineages)

private:
	struct Fit
	{
		int lineage;
		fix fit; // how near its full height it grows there, 0..1
	};
	using Fits = std::shared_ptr<const std::vector<Fit>>;
	Fits fitting(Layer layer, const Site &site, const std::array<fix, 3> &where) const;
	// each lineage that holds a spot and its weight there (choose's draw and mix's shares are of these): `each`
	// (lineage, weight) called for those over nothing
	template <class Each>
	void weigh(Layer layer, const Site &site, const Spot &spot, bool clumps, Each &&each) const;

	uint32_t m_seed;
	std::vector<Lineage> m_lineages;
	std::array<std::vector<int>, (size_t)Layer::Count> m_layers; // each layer's lineages
	mutable std::mutex m_lock; // (the kept plants: a cache, so a const forest grows them)
	// by id, each grown once: the first to ask grows it, any other asking meanwhile waits for it (sprint 141: six
	// emerge threads making neighbouring chunks all want the same trees at once, and grew 80% of them over again)
	mutable std::map<uint32_t, std::shared_future<std::shared_ptr<const Grown>>> m_grown;
	mutable std::map<uint32_t, std::shared_ptr<const Graph>> m_graphs; // by id: those only drawn (graph())
	mutable std::shared_mutex m_fits_lock;
	mutable std::unordered_map<uint64_t, Fits> m_fits; // by rounded site, layer and the patch of planet (fitting())
};

} // namespace flora
