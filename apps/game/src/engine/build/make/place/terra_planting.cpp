// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/make/place/terra_planting.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>

namespace terra {

namespace {

const s16 REACH = flora::MOST_REACH;
// a grassed node's wild spots, its grass thinnest to thickest (of plot::SPOTS)
const int SPOTS_LEAST = 2, SPOTS_MOST = 8;

// A roll from a roll and a step (fixed: the same plants on every machine)
u32 mixed(u32 a, u32 b)
{
	u32 h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	return h;
}
const size_t FEET_KEPT = 1 << 18; // (a few hundred chunks' columns)

} // namespace

Planting::Planting(Opts opts) : o(std::move(opts)), m_blocks(plantBlocks(o.ndef)) {}

void Planting::plant(BlockMakeData &data, MMVManip &vm, v3s16 lo, v3s16 hi)
{
	const content_t air = CONTENT_AIR;
	const Open open = [&](v3s16 p) { return vm.getNodeNoExNoEmerge(p).getContent() == air; };
	// (in the order of the world's coordinates, never the chunk's, so where two plants want a node every chunk lets the
	// same one have it; the trees first, every one, then what grows between them: a small plant set first took the node
	// a trunk stands in, and the trunk started over it, the plant inside it)
	for (const bool trees : { true, false })
	for (s16 z = lo.Z - REACH; z <= hi.Z + REACH; z++)
		for (s16 x = lo.X - REACH; x <= hi.X + REACH; x++) {
			const s16 out = std::max({ lo.X - x, x - hi.X, lo.Z - z, z - hi.Z });
			if (out > 0 && (!trees || !o.spot(x, z)))
				continue;
			const Foot foot = footAt(x, z, out <= 0); // (a copy: asking its neighbours may let the cache go)
			if (!foot.standing || foot.standing->tree != trees || foot.height >= hi.Y)
				continue;
			Standing s = *foot.standing;
			if (s.sloped)
				s.turn = downhill(x, z, s.mirror, lo, hi);
			const v3s16 at(x, foot.height + 1, z);
			if (!s.tree) {
				if (out > 0 || at.Y < lo.Y || !open(at))
					continue;
				vm.setNodeNoEmerge(at, MapNode(m_blocks.growth));
				data.sprigs[at] = { foot.seed, s.id, sprig::Sprig::poseOf(s.turn, s.mirror, false, foot.rise) };
				continue;
			}
			const std::shared_ptr<const flora::Grown> plant = foot.forest->grown(s.id);
			if (out > plant->reach || foot.height + 1 + plant->top < lo.Y)
				continue;
			// its crown (leaves, twigs, flowers): drawn by the client, from the sprig at its foot
			// (a tree stands on its node's face: the ground under it is levelled to it, so its wood, only ever in the
			// air over the ground, meets the ground whole; a small plant, only drawn, stands on the ground's own rise)
			const sprig::Sprig crown{ foot.seed, s.id, sprig::Sprig::poseOf(s.turn, s.mirror, true, 0) };
			if (out <= 0 && at.Y >= lo.Y && at.Y <= hi.Y) {
				data.sprigs[at] = crown;
			}
			place(*plant, foot.forest->traitsOf(s.id).colours, at, crown, lo, hi, m_blocks, vm, open, data.shapes);
		}
	// the ground's levelled under whatever stands on it, its rise let go (it stands at
	// its face): a tree's foot, a wide trunk's wood off it, a tree rooted in the next
	// chunk reaching in, a cactus (a rise under a walkable node can't be stood on)
	data.rises.erase(std::remove_if(data.rises.begin(), data.rises.end(), [&](const auto &r) {
		return o.ndef->get(vm.getNodeNoExNoEmerge(r.first + v3s16(0, 1, 0))).walkable;
	}), data.rises.end());
	// (sprint 170's swards are no more, Cody 15 Dec: "that was a new test that failed"; its record stays till it's taken out)
	grass(data, lo, hi);
}

void Planting::grass(BlockMakeData &data, v3s16 lo, v3s16 hi)
{
	for (s16 z = lo.Z; z <= hi.Z; z++)
		for (s16 x = lo.X; x <= hi.X; x++) {
			const Foot &foot = footAt(x, z, true);
			if (!foot.grass || foot.height < lo.Y || foot.height > hi.Y)
				continue;
			// as thick as its grass, its spots and what's in each drawn from where it is (the same on every machine)
			const int count = SPOTS_LEAST + foot.grass->density * (SPOTS_MOST - SPOTS_LEAST) / 255;
			u32 roll = mixed(foot.seed ^ ((u32)(u16)x << 16 | (u16)z), (u32)foot.height);
			plot::Plot plot;
			for (int i = 0, tries = 0; i < count && tries < plot::SPOTS * 2; tries++) {
				roll = mixed(roll, (u32)tries);
				plot::Spot &spot = plot.spots[roll % plot::SPOTS];
				if (!spot.empty())
					continue;
				const std::optional<u8> plant = o.crops.wild(mixed(roll, 0x57494c44u)); // "WILD"
				if (!plant)
					break;
				spot = { *plant, plot::WILD };
				i++;
			}
			if (!plot.empty())
				data.plots[v3s16(x, foot.height, z)] = plot;
		}
}

int Planting::downhill(s16 x, s16 z, bool mirror, v3s16 lo, v3s16 hi)
{
	// (as a turn takes +x: (x, z) → (−z, x) a quarter)
	static const v2s16 SIDES[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
	int best = 0;
	s32 lowest = S32_MAX;
	for (int k = 0; k < 4; k++) {
		const s16 nx = x + SIDES[k].X, nz = z + SIDES[k].Y;
		const bool own = nx >= lo.X && nx <= hi.X && nz >= lo.Z && nz <= hi.Z;
		const Foot &f = footAt(nx, nz, own);
		if (!f.known)
			continue;
		const s32 at = f.height * 16 + f.rise;
		if (at < lowest) {
			lowest = at;
			best = k;
		}
	}
	// (mirrored, its +x is −x before it's turned)
	return mirror ? (best + 2) % 4 : best;
}

const Planting::Foot &Planting::footAt(s16 x, s16 z, bool own)
{
	const u32 key = ((u32)(u16)x << 16) | (u16)z;
	// (one read past an earlier chunk, a tree spot, wasn't grassed: read again as its own, the same whatever came first)
	if (const auto found = m_feet.find(key); found != m_feet.end() && (!own || found->second.grassed))
		return found->second;
	if (m_feet.size() > FEET_KEPT)
		m_feet.clear();
	Foot &out = m_feet[key];
	out = { false, 0, 0, nullptr, 0, std::nullopt, own, std::nullopt };
	const std::optional<Land> land = o.land(x, z, own);
	if (!land)
		return out;
	const terra::Column &c = land->column;
	out.known = !c.space;
	out.height = c.height;
	out.rise = (s8)std::clamp(c.rise, -8, 7);
	if (c.space || c.water_above || c.lava || !land->world.code().processes.life)
		return out;
	out.forest = &land->forest;
	out.seed = land->world.code().seed_hash;
	const terragen::Cover cover = land->world.cover(c.at, c.ground);
	out.standing = standing(land->forest, c, cover, land->x, land->z);
	if (own)
		out.grass = sward(land->forest, c, cover, land->x, land->z);
	return out;
}

} // namespace terra
