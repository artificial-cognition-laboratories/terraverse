// Terraverse: the check's probe of felling (sprint 152: tests/checks/fell.sh). A tree the land grew near spawn,
// chopped from one side with an axe as a player's swings chop it: it must snap partway through, not before the
// first swing nor after the last of its trunk; fall as a machine with its crown; and come to rest as a log the
// axe's cuts work on, its stump left standing and its crown gone from where it stood.
#include "tests/probe/probe.h"

#include "src/server/app/server.h"
#include "src/server/game/fell/fell.h"
#include "src/server/game/forms/forms.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/server/world/run/machines/workshop/workshop.h"
#include "src/server/world/terra.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/map/map.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace probe {

namespace {

constexpr s16 AROUND = 48;    // nodes round spawn a tree's looked for
constexpr int MOST_SWINGS = 400;
constexpr float LONGEST = 40; // s it may take to fall and be laid

struct Run
{
	int pass = 0, fail = 0;
	float clock = 0;
	bool done = false;
};

// The first standing tree found in the area: its foot, and its trunk's node to chop (a layer above its
// foot, on its +x side). None if there's none.
std::optional<std::pair<fell::Trees::Tree, v3s16>> findTree(Context &c, v3s16 lo, v3s16 hi)
{
	Map &map = c.env().getMap();
	fell::Trees &trees = c.server()->terra().fell->trees;
	const v3s16 blo = getNodeBlockPos(lo), bhi = getNodeBlockPos(hi);
	for (s16 by = blo.Y; by <= bhi.Y; by++)
		for (s16 bz = blo.Z; bz <= bhi.Z; bz++)
			for (s16 bx = blo.X; bx <= bhi.X; bx++) {
				MapBlock *block = map.getBlockNoCreateNoEx(v3s16(bx, by, bz));
				if (!block)
					continue;
				std::vector<v3s16> feet;
				block->m_sprigs.each([&](v3s16 rel, const sprig::Sprig &s) {
					if (s.crown())
						feet.push_back(v3s16(bx, by, bz) * MAP_BLOCKSIZE + rel);
				});
				for (const v3s16 foot : feet)
					for (s16 up = 1; up <= 2; up++) {
						std::optional<v3s16> side;
						for (s16 x = 3; x >= -3 && !side; x--)
							if (c.group(c.node(foot + v3s16(x, up, 0)), "trunk"))
								side = foot + v3s16(x, up, 0);
						if (!side)
							continue;
						const std::optional<fell::Trees::Tree> tree = trees.at(map, *side);
						if (tree && tree->foot == foot)
							return std::pair{ *tree, *side };
					}
			}
	return std::nullopt;
}

// The nodes of a block's group in the box.
int countGroup(Context &c, v3s16 lo, v3s16 hi, const std::string &group)
{
	int n = 0;
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++)
				n += c.group(c.node(v3s16(x, y, z)), group) > 0;
	return n;
}

bool crownAt(Context &c, v3s16 foot)
{
	MapBlock *block = c.env().getMap().getBlockNoCreateNoEx(getNodeBlockPos(foot));
	bool found = false;
	if (block)
		block->m_sprigs.each([&](v3s16 rel, const sprig::Sprig &s) {
			found = found || (s.crown() && getNodeBlockPos(foot) * MAP_BLOCKSIZE + rel == foot);
		});
	return found;
}

} // namespace

void fellProbe(Context &c)
{
	auto r = std::make_shared<Run>();
	const auto check = [&c, r](bool ok, const std::string &what) {
		(ok ? r->pass : r->fail)++;
		c.say(std::string("FELL ") + (ok ? "ok   " : "FAIL ") + what);
	};
	const auto verdict = [&c, r] {
		c.say(format("FELL pass %d fail %d", r->pass, r->fail));
		c.finish();
	};
	const v3s16 at = c.spawn();
	const v3s16 lo = at - v3s16(AROUND, 24, AROUND), hi = at + v3s16(AROUND, 40, AROUND);
	c.after(1, [&c, check, verdict, r, lo, hi] {
		c.emerge(lo, hi, [&c, check, verdict, r, lo, hi] {
			// the official tools mod's axes are axes: what fells is a form, whoever made the item (sprint 152)
			const std::vector<std::string> axes = c.server()->terra().forms->items(*c.server()->idef(), "axe");
			const auto has = [&](const char *item) { return std::find(axes.begin(), axes.end(), item) != axes.end(); };
			check(has("tools:flint_axe") && has("tools:iron_axe"), format("the tools mod's axes are axes (%zu found)", axes.size()));
			const auto found = findTree(c, lo, hi);
			check(found.has_value(), "a standing tree grew near spawn");
			if (!found)
				return verdict();
			const auto &[tree, side] = *found;
			c.say(format("FELL tree at (%d,%d,%d), chopped at (%d,%d,%d)", tree.foot.X, tree.foot.Y, tree.foot.Z, side.X,
					side.Y, side.Z));
			c.follow(tree.foot, 40);
			fell::Fell &fell = *c.server()->terra().fell;
			// swung at its +x side, a third of the way up the node, until it goes
			std::optional<fell::Snap> snap;
			int swings = 0;
			try {
				while (!snap && swings < MOST_SWINGS) {
					swings++;
					snap = fell.chops.chop(c.server(), "axe", side, v3s16(1, 0, 0), v3s16(15, 5, 8));
				}
			} catch (const workshop::Refused &e) {
				check(false, format("chopped %d times, then refused: %s", swings, e.what()));
				return verdict();
			}
			check(snap.has_value(), format("it snaps, after %d swings", swings));
			check(swings > 1, "but not at the first");
			if (!snap)
				return verdict();
			check(snap->way_x > 0.5, format("it falls toward its notch (+x): way (%.2f, %.2f)", snap->way_x, snap->way_z));
			const v3s16 top_lo = tree.foot - v3s16(24, 16, 24), top_hi = tree.foot + v3s16(24, 32, 24);
			// (its own column: other trees stand near)
			const v3s16 own_lo = tree.foot - v3s16(3, 0, 3), own_hi = tree.foot + v3s16(3, 40, 3);
			const int standing = countGroup(c, own_lo, own_hi, "trunk");
			fell.felled.fall(c.server(), *snap);
			check(!crownAt(c, tree.foot), "its crown's gone from where it stood");
			const int stump = countGroup(c, own_lo, own_hi, "trunk");
			check(stump > 0 && stump < standing, format("its stump stands: %d of its %d trunk nodes", stump, standing));
			const v3s16 foot = tree.foot;
			c.eachStep([&c, check, verdict, r, foot, top_lo, top_hi](float dtime) {
				if (r->done)
					return;
				r->clock += dtime;
				const bool late = r->clock > LONGEST;
				if (!late && std::fmod(r->clock, 1.f) >= dtime)
					return; // (looked at once a second)
				const int logs = countGroup(c, top_lo, top_hi, "log");
				if (!logs && !late)
					return;
				r->done = true;
				check(logs > 0, format("it lies as a log of %d blocks, after %.1f s", logs, r->clock));
				// where it lies, each block with what's under and over it (for whoever reads the check)
				for (s16 x = top_lo.X; x <= top_hi.X; x++)
					for (s16 z = top_lo.Z; z <= top_hi.Z; z++)
						for (s16 y = top_lo.Y; y <= top_hi.Y; y++)
							if (c.group(c.node(v3s16(x, y, z)), "log")) {
								std::string col;
								for (s16 k = -2; k <= 2; k++)
									col += c.node(v3s16(x, y + k, z)) + " ";
								c.say(format("FELL at (%d,%d,%d) col: %s", x, y, z, col.c_str()));
							}
				verdict();
			});
		});
	});
}

} // namespace probe
