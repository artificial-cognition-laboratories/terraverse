// Terraverse: the check's probe of felling (sprint 152: tests/checks/fell.sh). A tree the land grew near spawn,
// chopped from one side with an axe as a player's swings chop it: it must snap partway through, not before the
// first swing nor after the last of its trunk; fall as a machine with its crown, its stump left standing and its
// crown gone from where it stood; go over on its hinge, lie still soon, and stay as it lies (sprint 156).
#include "tests/probe/probe.h"

#include "src/server/app/server.h"
#include "src/server/game/fell/fell.h"
#include "src/server/game/forms/forms.h"
#include "src/server/world/run/machines/piece/machine.h"
#include "src/server/world/run/machines/workshop/motion.h"
#include "src/server/world/run/machines/workshop/workshop.h"
#include "src/server/world/state/environment/serverenvironment.h"
#include "src/server/world/state/objects/entity_sao.h"
#include "src/server/world/terra.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/map/map.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <memory>
#include <set>

namespace probe {

namespace {

constexpr s16 AROUND = 48;    // nodes round spawn a tree's looked for
constexpr int MOST_SWINGS = 400;
constexpr float LONGEST = 40;  // s it may take to fall and lie still
constexpr float SOON = 20;     // s: a tree that takes longer than this to lie still skates (sprint 156)
constexpr float RESTING = 0.2f; // nodes/s: under this, it's still
constexpr double SMOOTH = 50;  // ms: no step of its fall takes longer

struct Run
{
	int pass = 0, fail = 0;
	float clock = 0;
	bool done = false;
	// the server's steps while it falls, the work each did (its thread's CPU time: the probe runs on it, so
	// what's between one step's call and the next is that step, without its sleep): what a player feels as lag
	double last = 0;
	double longest_ms = 0, total_ms = 0;
	int steps = 0;
	u16 object = 0;
	float still = 0;
};

// The biggest standing tree found in the area (the most wood: big trees are what's dear to fell): its foot,
// and its trunk's node to chop (a layer above its foot, on its +x side). None if there's none.
std::optional<std::pair<fell::Trees::Tree, v3s16>> findTree(Context &c, v3s16 lo, v3s16 hi)
{
	Map &map = c.env().getMap();
	fell::Trees &trees = c.server()->terra().fell->trees;
	std::optional<std::pair<fell::Trees::Tree, v3s16>> best;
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
						if (tree && tree->foot == foot && (!best || tree->wood->size() > best->first.wood->size()))
							best = std::pair{ *tree, *side };
					}
			}
	return best;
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
			// swung at its +x side, a third of the way up the node, until it goes; a trunk too thick to go through
			// from there (the axe's reach runs out) is chopped round from its other sides after, as a feller does:
			// each side across its width, a column at a time, into the notch as it deepens as far as the middle
			const v3s16 ways[4] = { v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 0, 1), v3s16(0, 0, -1) };
			std::optional<fell::Snap> snap;
			int swings = 0;
			for (const v3s16 face : ways) {
				const v3s16 across(face.Z != 0, 0, face.X != 0);
				const v3s16 aim(face.X > 0 ? 15 : face.X < 0 ? 0 : 8, 5, face.Z > 0 ? 15 : face.Z < 0 ? 0 : 8);
				for (s16 l = -3; l <= 3 && !snap; l++) {
					const v3s16 column(tree.foot.X, side.Y, tree.foot.Z);
					for (s16 k = 3; k >= 0 && !snap && swings < MOST_SWINGS; k--) {
						const v3s16 at = column + across * l + face * k;
						if (!c.group(c.node(at), "trunk"))
							continue;
						try {
							for (;;) {
								swings++;
								if ((snap = fell.chops.chop(c.server(), "axe", at, face, aim)))
									break;
							}
						} catch (const workshop::Refused &) {
						}
					}
				}
			}
			if (!snap) {
				check(false, format("chopped %d times all round, and it stands", swings));
				return verdict();
			}
			check(snap.has_value(), format("it snaps, after %d swings", swings));
			check(swings > 1, "but not at the first");
			if (!snap)
				return verdict();
			check(std::fabs(snap->way_x) > 0.5, format("it falls along the way it's chopped (x): way (%.2f, %.2f)", snap->way_x, snap->way_z));
			const v3s16 top_lo = tree.foot - v3s16(24, 16, 24), top_hi = tree.foot + v3s16(24, 32, 24);
			// (its own column: other trees stand near)
			const v3s16 own_lo = tree.foot - v3s16(3, 0, 3), own_hi = tree.foot + v3s16(3, 40, 3);
			const int standing = countGroup(c, own_lo, own_hi, "trunk");
			const auto falls = std::chrono::steady_clock::now();
			const auto machinesNear = [&c](v3s16 at) {
				std::vector<ServerActiveObject *> found;
				c.server()->getEnv().getObjectsInsideRadius(found, intToFloat(at, BS), 40 * BS, [](ServerActiveObject *o) {
					auto *e = dynamic_cast<EntitySAO *>(o);
					return e && !e->accessObjectProperties()->piece.empty();
				});
				std::set<u16> ids;
				for (ServerActiveObject *o : found)
					ids.insert(o->getId());
				return ids;
			};
			const std::set<u16> before = machinesNear(tree.foot);
			fell.felled.fall(c.server(), *snap);
			for (u16 id : machinesNear(tree.foot))
				if (!before.count(id))
					r->object = id;
			check(r->object != 0, "it's a machine");
			c.say(format("FELL made to fall in %.1f ms (%zu blocks of wood in the tree)",
					std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - falls).count(), tree.wood->size()));
			check(!crownAt(c, tree.foot), "its crown's gone from where it stood");
			const int stump = countGroup(c, own_lo, own_hi, "trunk");
			check(stump > 0 && stump < standing, format("its stump stands: %d of its %d trunk nodes", stump, standing));
			c.eachStep([&c, check, verdict, r, top_lo, top_hi](float dtime) {
				if (r->done)
					return;
				r->clock += dtime;
				timespec cpu;
				clock_gettime(CLOCK_THREAD_CPUTIME_ID, &cpu);
				const double now = cpu.tv_sec * 1e3 + cpu.tv_nsec / 1e6;
				if (r->steps++ > 0) {
					const double ms = now - r->last;
					r->longest_ms = std::max(r->longest_ms, ms);
					r->total_ms += ms;
				}
				r->last = now;
				const bool late = r->clock > LONGEST;
				if (!late && std::fmod(r->clock, 1.f) >= dtime)
					return; // (looked at once a second)
				workshop::Motion &motion = c.server()->getWorkshop()->motion();
				auto *obj = dynamic_cast<EntitySAO *>(c.server()->getEnv().getActiveObject(r->object));
				const std::optional<v3f> v = obj ? motion.velocity(r->object) : std::nullopt;
				if (obj) {
					const v3f u = workshop::turned(workshop::quatOf(obj->getRotation()), v3f(0, 1, 0));
					c.say(format("FELL   %.0f s: mass %.0f kg, moving %.2f nodes/s, leaning %.0f° toward (%.2f, %.2f)", r->clock,
							motion.mass(r->object).value_or(-1), v ? v->getLength() / BS : -1.f,
							std::acos(std::clamp(u.Y, -1.f, 1.f)) * 180 / (float)M_PI, u.X, u.Z));
				}
				r->still = v && r->clock > 3 && v->getLength() / BS < RESTING ? r->still + 1 : 0;
				if (obj && r->still < 2 && !late)
					return;
				r->done = true;
				c.say(format("FELL steps while it fell: %d, %.1f ms each, the longest %.1f ms", r->steps,
						r->total_ms / std::max(1, r->steps - 1), r->longest_ms));
				check(obj != nullptr, "it's still there");
				if (!obj)
					return verdict();
				const v3f up = workshop::turned(workshop::quatOf(obj->getRotation()), v3f(0, 1, 0));
				const float lean = std::acos(std::clamp(up.Y, -1.f, 1.f)) * 180 / (float)M_PI;
				const v3f at = obj->getBasePosition() / BS;
				check(r->still >= 2 && r->clock - 2 < SOON, format("it lies still, after %.0f s (moving at %.2f nodes/s)", r->clock - 2,
						v ? v->getLength() / BS : -1.f));
				// (in a close stand it may hang on its neighbours, as trees do: it's over all the same)
				check(lean > 20, format("it went over: it lies leaning %.0f°%s, at (%.1f, %.1f, %.1f)", lean,
						lean < 60 ? ", hung on what's round it" : "", at.X, at.Y, at.Z));
				piece::Machine m(c.server());
				m.read(obj->accessObjectProperties()->piece);
				size_t blocks = 0;
				for (const piece::Machine::Part &p : m.parts())
					p.object.built().each([&](v3s16, MapNode, const shape::Shape *) { blocks++; });
				size_t puffs = 0;
				for (const piece::Machine::Rod &rod : m.rods())
					puffs += rod.density > 0;
				check(!m.rods().empty() && !m.crowns().empty(), format("it keeps its %zu blocks of wood and its crown, colliding as %zu rods "
						"and %zu puffs of leaves", blocks, m.rods().size() - puffs, puffs));
				check(countGroup(c, top_lo, top_hi, "log") == 0, "nothing's laid in its place");
				check(r->longest_ms < SMOOTH, format("no step of its fall took longer than %.0f ms", SMOOTH));
				verdict();
			});
		});
	});
}

} // namespace probe
