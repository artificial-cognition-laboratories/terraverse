// Terraverse: the check's probe of felling (sprint 152: tests/checks/fell.sh). A tree the land grew near spawn,
// chopped from one side with an axe as a player's swings chop it: it must snap partway through, not before the
// first swing nor after the last of its trunk; fall as a machine with its crown, its stump left standing and its
// crown gone from where it stood; go over on its hinge, lie still soon, and stay as it lies (sprint 156).
#include "library/platform/error/error.h"
#include "tests/probe/probe.h"
#include "tests/unit/cpu_time.h"

#include "src/server/server.h"
#include "src/engine/runtime/game/fell/fell.h"
#include "src/engine/build/define/forms/forms.h"
#include "src/engine/runtime/game/plant/plant.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/engine/runtime/sim/machines/piece/machine.h"
#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/game/pick/pick.h"
#include "src/engine/runtime/game/harvest/harvest.h"
#include "src/engine/runtime/game/picked/picked.h"
#include "src/engine/build/define/content/nodemetadata.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <functional>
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
						const std::optional<fell::Trees::Tree> tree = trees.at(map, *side, *c.server()->terra().forests);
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

// /plant (sprint 176): the world's species grown by hand near `near`, on the ground there: a tree felling knows as a
// standing tree, a small plant its sprig; an unknown species and a grass refused
void pickChecks(Context &c, const std::function<void(bool, const std::string &)> &check, v3s16 foot);

void plantChecks(Context &c, const std::function<void(bool, const std::string &)> &check, v3s16 near)
{
	const flora::Table &table = *c.server()->terra().forests->species();
	check(!table.empty(), format("the world has plant species (%zu)", table.size()));
	const auto refused = [&](v3s16 foot, const std::string &species) {
		try {
			plant::grow(c.server()->world(), foot, species);
		} catch (const std::invalid_argument &e) {
			return std::string(e.what());
		}
		return std::string();
	};
	Map &map = c.env().getMap();
	// the node over the ground at (x, z): down from high over `near`
	const auto ground = [&](s16 x, s16 z) { return plant::groundUnder(c.server()->world(), v3s16(x, near.Y + 30, z), 60); };
	check(refused(near, "flora:nosuchplant").find("no species") != std::string::npos, "an unknown species is refused");
	// a kind of each: a tree, a small plant, a grass; tried in turn at a few places till one lives there
	std::string why = "no ground"; // the last refusal: what a check that fails says
	const auto grows = [&](const std::function<bool(const flora::Lineage &)> &kind, s16 dx) -> std::optional<std::pair<v3s16, std::string>> {
		const flora::Forest &any = c.server()->terra().forests->of(0); // (its species' genes are the table's, whatever the world)
		for (size_t s = 0; s < table.size(); s++)
			for (s16 k = 0; k < 12 && table[s] && kind(any.all()[s * flora::KIN]); k++) {
				// (round about: some of it's under water, which grows nothing)
				const std::optional<v3s16> foot = ground(near.X + dx + 7 * (k % 4) - 10, near.Z + 9 * (k / 4) - 9);
				if (!foot)
					continue;
				const std::string no = refused(*foot, table[s]->id);
				if (!no.empty())
					why = no;
				if (no.empty())
					return std::pair{ *foot, table[s]->id };
			}
		return std::nullopt;
	};
	const auto group = [](const flora::Lineage &l) { return std::string(flora::preset::rows()[(size_t)l.preset].preset.group); };
	const auto tree = grows([](const flora::Lineage &l) { return l.genes[(int)flora::Gene::Height] >= terragen::toFix(10); }, 0);
	check(tree.has_value(), "a tree species is grown" + (tree ? std::string() : ": " + why));
	if (tree) {
		c.say(format("FELL planted %s at (%d,%d,%d)", tree->second.c_str(), tree->first.X, tree->first.Y, tree->first.Z));
		check(crownAt(c, tree->first), "its crown's at its foot");
		bool standing = false;
		for (s16 up = 0; up <= 2 && !standing; up++)
			standing = c.server()->terra().fell->trees.at(map, tree->first + v3s16(0, up, 0), *c.server()->terra().forests).has_value();
		check(standing, "and felling knows it for a standing tree");
	}
	const auto small = grows([&](const flora::Lineage &l) {
		return l.genes[(int)flora::Gene::Height] < terragen::toFix(1) && group(l) != "Grasses" && group(l) != "Covers";
	}, 20);
	check(small.has_value(), "a small plant's species is grown" + (small ? std::string() : ": " + why));
	if (small) {
		MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(small->first));
		check(c.node(small->first) == "core:growth" && block && block->m_sprigs.get(small->first - block->getPosRelative()),
				"as its sprig on a core:growth");
	}
	for (size_t s = 0; s < table.size(); s++)
		if (table[s] && group(c.server()->terra().forests->of(0).all()[s * flora::KIN]) == "Grasses") {
			check(refused(near, table[s]->id).find("grass") != std::string::npos, "a grass is refused: it grows as a sward");
			break;
		}
	// its fruit picked one at a time (sprint 178): plants grown in turn, a tree or a small one, till one bears a few
	std::optional<v3s16> bearing;
	size_t tried = 0;
	const flora::Forest &any = c.server()->terra().forests->of(0);
	for (size_t sp = 0; sp < table.size() && !bearing; sp++) {
		if (!table[sp])
			continue;
		const flora::Lineage &l = any.all()[sp * flora::KIN];
		if (group(l) == "Grasses" || group(l) == "Covers")
			continue;
		for (s16 k = 0; k < 8 && !bearing; k++) {
			const std::optional<v3s16> foot = ground(near.X + 32 + 3 * (s16)((sp + k) % 6), near.Z - 9 + 3 * (s16)((sp + k) / 6 % 9));
			if (!foot)
				continue;
			const std::string no = refused(*foot, table[sp]->id);
			if (!no.empty()) {
				why = no;
				continue;
			}
			tried++;
			MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(*foot));
			const sprig::Sprig *s = block ? block->m_sprigs.get(*foot - block->getPosRelative()) : nullptr;
			if (s && c.server()->terra().forests->of(s->forest).graph(s->id)->fruits.size() >= 2)
				bearing = *foot;
			break; // (grown: it bears or not here; the next species)
		}
	}
	c.say(format("FELL grew %zu plants looking for fruit (the last refusal: %s)", tried, why.c_str()));
	check(bearing.has_value(), "a plant bearing fruit is grown");
	if (!bearing)
		return;
	pickChecks(c, check, *bearing);
}

// Its fruit picked: one taken is given and kept as picked, it can't be taken twice nor from afar, and a small plant
// broken gives only the rest
void pickChecks(Context &c, const std::function<void(bool, const std::string &)> &check, v3s16 foot)
{
	Map &map = c.env().getMap();
	MapBlock *block = map.getBlockNoCreateNoEx(getNodeBlockPos(foot));
	const sprig::Sprig s = *block->m_sprigs.get(foot - block->getPosRelative());
	const flora::Forests &forests = *c.server()->terra().forests;
	const size_t fruits = forests.of(s.forest).graph(s.id)->fruits.size();
	const v3f eye = intToFloat(foot + v3s16(0, 1, 2), BS);
	const auto refusal = [&](u16 fruit, v3f from) {
		try {
			pick::taken(c.server()->world(), foot, fruit, from);
		} catch (const std::invalid_argument &e) {
			return std::string(e.what());
		}
		return std::string();
	};
	const ItemStack first = pick::taken(c.server()->world(), foot, 0, eye);
	c.say(format("FELL picked %u %s of %zu bunches", first.count, first.name.c_str(), fruits));
	check(!first.empty() && first.metadata.getString("lineage") != "", "a fruit picked is given, its lineage on it");
	const NodeMetadata *meta = map.getNodeMetadata(foot);
	check(meta && meta->getString(picked::KEY) == "1", "it's kept as picked at the plant's foot");
	check(refusal(0, eye).find("already") != std::string::npos, "it can't be picked twice");
	check(refusal(1, eye + v3f(0, 0, 40 * BS)).find("reach") != std::string::npos, "nor from afar");
	check(refusal((u16)fruits, eye).find("no such") != std::string::npos, "nor one it doesn't have");
	if (s.crown()) {
		c.say("FELL (a tree: its crown isn't broken, so nothing more)");
		return;
	}
	const std::optional<std::vector<ItemStack>> broken = c.server()->terra().harvest->broken(map, foot, c.server()->idef(), forests);
	const ItemStack rest = c.server()->terra().harvest->fruit(forests, s.forest, s.id, fruits - 1, c.server()->idef());
	u16 given = 0;
	for (const ItemStack &i : broken ? *broken : std::vector<ItemStack>())
		given += i.name == first.name ? i.count : 0;
	check(given == rest.count, format("broken, it gives only the rest (%u, the rest %u)", given, rest.count));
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
			plantChecks(c, check, c.spawn() + v3s16(14, 0, -14));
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
								if ((snap = fell.chops.chop(c.server()->world(), "axe", at, face, aim)))
									break;
							}
						} catch (const err::Error &) {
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
			fell.felled.fall(c.server()->world(), *snap);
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
				const double now = threadCpuMs();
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
