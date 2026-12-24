// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/ground/ground.h" // Terraverse: SMOOTH
#include "src/engine/build/make/place/terra_planting.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/runtime/state/map/map.h"
#include <algorithm>

namespace terra {

namespace {

const s16 REACH = flora::MOST_REACH;
// a turf node's wild spots, thinnest to thickest (of plot::SPOTS): most land is grassed (sprint 193), thinned by
// shade, dry, cold and steep ground; floragen's sward, where it grows, thickens it
const int SPOTS_LEAST = 4, SPOTS_MOST = 16;
// of a node's spots, thousandths that stand among the carpet rather than being it, least to most (its drifts)
const u32 AMONG_LEAST = 30, AMONG_MOST = 260;
// bare patches: where this noise (over ~10 blocks) is under it, a field thins to its least
const terragen::fix BARE_UNDER = terragen::ONE * 22 / 100;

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

// How thick a turf node's wild plants stand here, 0..255: wet and warm enough, in the light, not steep; floragen's
// sward thickening it where it grows
int thickness(const crops::Crops::Place &p, int sward);
// How tall a sward stands here, 0..1 (sprint 193): tall in damp, fertile, open and level ground (hollows, banks,
// meadows), short on dry crests, thin soil, steep ground and in shade; a gentle noise over a dozen blocks between
terragen::fix statureAt(const flora::Site &site, const terragen::Cover &cover, s32 x, s32 z, u32 seed);
// A spot's stature, from its place's and a jitter of its own (so where tall meets short they interfinger)
int statureOf(terragen::fix field, u32 roll);

} // namespace

Planting::Planting(Opts opts) : o(std::move(opts)), m_blocks(plantBlocks(o.ndef)), m_tree(tree::blocks(o.ndef)) {}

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
			// TEMP(2026-12-22): small plants aren't planted while the game's on whole blocks: only its trees, drawn at
			// quarters (terra_flora.cpp's WOOD_GRAIN). A tree of blocks (terra_tree.h) is kept, unused, for a world
			// that wants Luanti's.
			if (!s.tree)
				continue;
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
			if (!foot.soil || foot.height < lo.Y || foot.height > hi.Y)
				continue;
			const crops::Crops::Here swards = o.crops.wildHere(foot.place, crops::Crops::Layer::Swards);
			const crops::Crops::Here among = o.crops.wildHere(foot.place, crops::Crops::Layer::Among);
			if (swards.empty() && among.empty())
				continue;
			// what stands among the carpet: a share of the spots, more in its own drifts (a flowery bank, a clearing of
			// wild veg), the rest the carpet's
			const u32 amongShare = AMONG_LEAST + (u32)((int64_t)crops::drift(foot.place.x, foot.place.z, foot.seed ^ 0x414D4F4Eu, 20) * // "AMON"
				(AMONG_MOST - AMONG_LEAST) / terragen::ONE);
			// as thick as the place allows, its spots and what's in each drawn from where it is (the same on every machine)
			int thick = thickness(foot.place, foot.grass ? foot.grass->density : 0);
			const terragen::fix bare = crops::drift(foot.place.x, foot.place.z, foot.seed ^ 0x42415245u, 10); // "BARE"
			if (bare < BARE_UNDER)
				thick = thick * bare / BARE_UNDER / 3;
			const int count = SPOTS_LEAST * (bare < BARE_UNDER / 2 ? 0 : 1) + thick * (SPOTS_MOST - SPOTS_LEAST) / 255;
			// a wild crop's stand: most of the node its, the rest the carpet's
			const std::optional<u8> stand = o.crops.standHere(foot.place);
			u32 roll = mixed(foot.seed ^ ((u32)(u16)x << 16 | (u16)z), (u32)foot.height);
			plot::Plot plot;
			for (int i = 0, tries = 0, most = stand ? std::max(count, 14) : count; i < most && tries < plot::SPOTS * 4; tries++) {
				roll = mixed(roll, (u32)tries);
				plot::Spot &spot = plot.spots[roll % plot::SPOTS];
				if (!spot.empty())
					continue;
				if (stand && mixed(roll, 0x5354414Eu) % 16 < 12) { // "STAN"
					spot = { *stand, plot::WILD };
					i++;
					continue;
				}
				const bool accent = swards.empty() || (!among.empty() && mixed(roll, 0x41434354u) % 1000 < amongShare); // "ACCT"
				std::optional<u8> plant = crops::Crops::pick(accent ? among : swards, mixed(roll, 0x57494c44u)); // "WILD"
				// a grass at the stature the place gives it; one with none there doesn't grow on this spot
				if (plant && o.crops.of(plot::Spot{ *plant, 0 })->family >= 0) {
					plant = o.crops.sibling(*plant, statureOf(foot.place.stature, mixed(roll, 0x53544154u))); // "STAT"
					if (!plant)
						continue;
				}
				if (!plant)
					break;
				// (2026-12-22) a plant over several spots takes its whole cell, each free, and only on flat ground (the
				// columns round it as high: smoothed, a step's riser would run through it)
				const int cells = plot::cellsOf(o.crops.of(plot::Spot{ *plant, 0 })->width), at = (int)(&spot - plot.spots.data());
				bool free = true;
				plot::eachIn(at, cells, [&](int k) { free = free && plot.spots[k].empty(); });
				if (!free || (cells > 1 && !flat(x, z, foot.height, lo, hi)))
					continue;
				plot::eachIn(at, cells, [&](int k) { plot.spots[k] = { *plant, plot::WILD }; });
				i++;
			}
			if (!plot.empty())
				data.plots[v3s16(x, foot.height, z)] = plot;
		}
}

// Whether the ground round (x, z) stands as high as it, all eight columns, and rises as far over their faces: its
// smoothed quarters level, no step runs through its node
bool Planting::flat(s16 x, s16 z, s16 height, v3s16 lo, v3s16 hi)
{
	const Foot centre = footAt(x, z, true);
	for (int dz = -1; dz <= 1; dz++)
		for (int dx = -1; dx <= 1; dx++) {
			const s16 nx = x + dx, nz = z + dz;
			const Foot &f = footAt(nx, nz, nx >= lo.X && nx <= hi.X && nz >= lo.Z && nz <= hi.Z);
			if (!f.known || f.height != height || f.rise != centre.rise)
				return false;
		}
	return true;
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
	out = { false, 0, 0, nullptr, 0, std::nullopt, own, std::nullopt, false, {} };
	const std::optional<Land> land = o.land(x, z, own);
	if (!land)
		return out;
	const terra::Column &c = land->column;
	out.known = !c.space;
	out.height = c.height;
	// (on the block's face where the ground's whole blocks: ground::SMOOTH)
	out.rise = ground::SMOOTH ? (s8)std::clamp(c.rise, -8, 7) : 0;
	if (c.space || c.water_above || c.lava || !land->world.code().processes.life)
		return out;
	out.forest = &land->forest;
	out.seed = land->world.code().seed_hash;
	const terragen::Cover cover = land->world.cover(c.at, c.ground);
	out.standing = standing(land->forest, c, cover, land->x, land->z);
	if (own) {
		out.grass = sward(land->forest, c, cover, land->x, land->z);
		const flora::Site site = siteOf(c, cover, flora::Forest::Layer::Sward);
		out.soil = c.top == o.soil && c.made_of.depth > 0 && c.made_of.stones < terragen::ONE * 8 / 10;
		out.place = { site.heat, site.wet, site.light, statureAt(site, cover, land->x, land->z, out.seed), site.bank, land->x, land->z, out.seed };
	}
	return out;
}

namespace {

terragen::fix statureAt(const flora::Site &site, const terragen::Cover &cover, s32 x, s32 z, u32 seed)
{
	using terragen::ONE;
	using terragen::fix;
	const auto mul = [](fix a, fix b) { return (fix)((int64_t)a * b / ONE); };
	fix s = ONE / 2;
	s += mul(site.wet, ONE * 35 / 100) + (site.bank ? ONE / 5 : 0);
	s += mul(cover.fertility - ONE / 2, ONE * 4 / 10);
	s -= mul(std::clamp<fix>(cover.slope, 0, ONE), ONE * 3 / 10);
	s -= mul(ONE - site.light, ONE * 3 / 10);
	s += mul(crops::drift(x, z, seed ^ 0x48454947u, 14) - ONE / 2, ONE * 13 / 10); // "HEIG"
	s += mul(crops::drift(x, z, seed ^ 0x4C4F4E47u, 48) - ONE / 2, ONE * 6 / 10); // "LONG"
	return std::clamp<fix>(s, 0, ONE);
}

int statureOf(terragen::fix field, u32 roll)
{
	using terragen::ONE;
	const terragen::fix s = field + (terragen::fix)((int64_t)(roll % 1024) * ONE / 1024 / 6) - ONE / 12;
	return s < ONE * 40 / 100 ? 0 : s < ONE * 60 / 100 ? 1 : 2;
}

int thickness(const crops::Crops::Place &p, int sward)
{
	using terragen::ONE;
	const auto ramp = [](terragen::fix v, terragen::fix lo, terragen::fix hi) {
		return (int)std::clamp<int64_t>((int64_t)(v - lo) * 255 / (hi - lo), 0, 255);
	};
	// dry ground thins it from wet −0.6 (a desert's scatter) to −0.1; cold from heat −0.7 to −0.3; shade under a
	// closed wood to a third
	// (a field: whole where it's green, wet enough and lit; thinned only toward the dry, the cold and deep shade)
	int t = std::min(ramp(p.wet, -ONE * 6 / 10, -ONE * 2 / 10), ramp(p.heat, -ONE * 7 / 10, -ONE * 4 / 10));
	t = t * (110 + ramp(p.light, ONE / 10, ONE * 5 / 10) * 145 / 255) / 255;
	return std::max(t, sward);
}

} // namespace

} // namespace terra
