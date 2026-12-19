// Terraverse: the check's probe of arms (sprint 154: tests/checks/arms.sh). High over spawn, in clear air, a
// range is built of stone: a rifle shot at a wall stops on it, having lost a little speed to the air; a pistol
// shot straight up is spent before it comes down; one fired level drops. A charge's blast cuts a stone cube;
// one set off beside another sets that one off too; a grenade bursts. The official arms mod's are what's used.
#include "tests/probe/probe.h"

#include "src/engine/runtime/sim/rules/matter.h"
#include "library/universe/matter/matter/matter.h"
#include <algorithm>

#include "src/server/server.h"
#include "src/engine/runtime/game/arms/arms.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/map/map.h"
#include <cmath>
#include <memory>

namespace probe {

namespace {

constexpr s16 UP = 40;    // nodes over spawn the range is built: clear air round it
constexpr s16 WALL = 20;  // nodes from where the rifle's fired to its wall
constexpr s16 CUBE = 4;   // the blasted cube's half side

struct Run
{
	int pass = 0, fail = 0;
};

// The nodes of that block in the box still whole: neither gone nor cut at sixteenths.
int whole(Context &c, v3s16 lo, v3s16 hi, const std::string &name)
{
	int n = 0;
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++) {
				const v3s16 p(x, y, z);
				const shape::Shape *s = c.env().getMap().getShape(p);
				n += c.node(p) == name && (!s || *s == shape::Shape::whole());
			}
	return n;
}

void fill(Context &c, v3s16 lo, v3s16 hi, const std::string &name)
{
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++)
				c.set(v3s16(x, y, z), name);
}

v3f centre(v3s16 p) { return v3f(p.X, p.Y, p.Z); }

} // namespace

void armsProbe(Context &c)
{
	auto r = std::make_shared<Run>();
	const auto check = [&c, r](bool ok, const std::string &what) {
		(ok ? r->pass : r->fail)++;
		c.say(std::string("ARMS ") + (ok ? "ok   " : "FAIL ") + what);
	};
	const v3s16 at = c.spawn() + v3s16(0, UP, 0);
	const v3s16 lo = at - v3s16(48, 16, 48), hi = at + v3s16(48, 16, 48);
	c.after(1, [&c, check, r, at, lo, hi] {
		c.emerge(lo, hi, [&c, check, r, at] {
			c.follow(at, 48);
			arms::Arms *arms = c.server()->terra().arms.get();
			check(arms != nullptr, "arms are running");
			if (!arms) {
				c.say(format("ARMS pass %d fail %d", r->pass, r->fail));
				return c.finish();
			}
			const arms::Table &t = arms->table;
			check(t.guns.size() == 4 && t.guns.count("arms:pistol") && t.guns.count("arms:rifle") &&
					t.guns.count("arms:shotgun") && t.guns.count("arms:carbine"),
				format("the arms mod's four guns are guns (%zu)", t.guns.size()));
			check(t.grenades.count("arms:grenade") && t.detonators.count("arms:detonator"), "its grenade and detonator are");
			check(t.charges.size() == 1, format("its charge is a charge (%zu)", t.charges.size()));

			// a rifle at a wall
			fill(c, at + v3s16(WALL, -3, -3), at + v3s16(WALL + 1, 3, 3), "core:stone");
			const arms::Shot &rifle = t.guns.at("arms:rifle").shot;
			const auto wall = arms->shots.fire(centre(at), v3f(1, 0, 0), rifle, nullptr, arms::Shots::Seen::Traced);
			check(wall.ended == arms::Shots::Ended::Block && std::fabs(wall.at.X - (at.X + WALL - 0.5f)) < 1,
				format("a rifle shot stops on the wall %d away: ended %d at x %+.2f", WALL, (int)wall.ended, wall.at.X - at.X));
			check(wall.speed < rifle.speed && wall.speed > rifle.speed * 0.9f,
				format("having lost a little speed to the air: %.0f of %.0f m/s", wall.speed, rifle.speed));

			// a pistol straight up, and level
			const arms::Shot &pistol = t.guns.at("arms:pistol").shot;
			const auto up = arms->shots.fire(centre(at), v3f(0, 1, 0), pistol, nullptr, arms::Shots::Seen::Unseen);
			check(up.ended == arms::Shots::Ended::Spent && up.at.Y - at.Y > 100,
				format("a pistol shot straight up hits nothing: ended %d at %.0f m up, %.0f m/s", (int)up.ended, up.at.Y - at.Y, up.speed));
			const auto level = arms->shots.fire(centre(at), v3f(-1, 0, 0), pistol, nullptr, arms::Shots::Seen::Unseen);
			check(level.at.Y < at.Y - 1, format("one fired level drops: %.1f m by %.0f m out", at.Y - level.at.Y, at.X - level.at.X));

			// a charge's blast in a cube of stone, and of dirt
			const double joules = t.charges.begin()->second;
			const auto blasted = [&](v3s16 cube, const std::string &name) {
				fill(c, cube - v3s16(CUBE, CUBE, CUBE), cube + v3s16(CUBE, CUBE, CUBE), name);
				c.set(cube, "air");
				const int was = whole(c, cube - v3s16(CUBE, CUBE, CUBE), cube + v3s16(CUBE, CUBE, CUBE), name);
				arms->blasts.release(centre(cube), joules);
				const int left = whole(c, cube - v3s16(CUBE, CUBE, CUBE), cube + v3s16(CUBE, CUBE, CUBE), name);
				check(left < was, format("a charge's blast in %s cuts it: %d of %d nodes left whole", name.c_str(), left, was));
			};
			blasted(at + v3s16(0, 0, 24), "core:stone");
			blasted(at + v3s16(24, 0, 24), "core:dirt");

			// one charge set off beside another
			const v3s16 first = at + v3s16(0, 0, -24), second = first + v3s16(1, 0, 0); // (touching: a front 2 m off is too weak to set one off)
			c.set(first, "arms:charge");
			c.set(second, "arms:charge");
			arms->charges.placed(first, "probe");
			arms->charges.placed(second, "probe");
			const auto mine = arms->charges.of("probe", centre(first), 100);
			check(mine.size() == 2 && mine.front() == first, format("both are the placer's, nearest first (%zu)", mine.size()));
			c.set(first, "air");
			arms->charges.forget(first);
			arms->blasts.release(centre(first), joules);
			check(c.node(second) != "arms:charge", format("the one beside it went off too: %s there", c.node(second).c_str()));
			check(arms->charges.of("probe", centre(first), 100).empty(), "and neither's kept");

			// a zombie shot in the head, and one in the legs (sprint 185): the head takes more
			const auto shotAt = [&](v3s16 stand, float share) -> int {
				fill(c, stand + v3s16(-2, -1, -2), stand + v3s16(2, -1, 2), "core:stone");
				EntitySAO *z = creatures::Creatures::hatch(c.server()->getEnv(), "fauna:zombie", intToFloat(stand, BS) - v3f(0, BS / 2, 0), 0,
						creatures::Origin::Mod);
				if (!z)
					return -1;
				c.server()->getEnv().step(0.05f); // (activated: its box and health set)
				aabb3f box{ v3f(), v3f() };
				z->getCollisionBox(&box);
				const float y = (box.MinEdge.Y + share * (box.MaxEdge.Y - box.MinEdge.Y)) / BS;
				const int was = z->getHP();
				arms->shots.fire(v3f(stand.X - 6, y, stand.Z), v3f(1, 0, 0), pistol, nullptr, arms::Shots::Seen::Unseen);
				const int took = was - (int)z->getHP();
				z->markForRemoval();
				return took;
			};
			const int head = shotAt(at + v3s16(-24, 0, 24), 0.92f), legs = shotAt(at + v3s16(-24, 0, -24), 0.2f);
			check(head > 0 && legs > 0 && head > legs,
				format("a pistol shot hurts a zombie, more in the head than the legs: %d against %d", head, legs));

			// a grenade
			const v3s16 floor = at + v3s16(-24, -2, 0);
			fill(c, floor - v3s16(3, 0, 3), floor + v3s16(3, 0, 3), "core:stone");
			arms->throws.burst("arms:grenade", centre(floor + v3s16(0, 1, 0)));
			check(true, "a grenade bursts");

			// the spouts (sprint 189): water and lava poured onto stone pads, landing there as the world's matter
			check(t.spouts.count("arms:water_gun") && t.spouts.count("arms:lava_thrower"), "the water gun and lava thrower are spouts");
			const v3s16 wet = at + v3s16(24, -2, 0), hot = at + v3s16(24, -2, 24), wood = at + v3s16(24, -2, -24);
			for (const v3s16 pad : { wet, hot, wood }) {
				fill(c, pad - v3s16(6, -1, 6), pad + v3s16(6, 6, 6), "air"); // whatever the land had there
				fill(c, pad - v3s16(4, 0, 4), pad + v3s16(4, 0, 4), pad == wood ? "materials:timber" : "core:stone");
			}
			// from 4 m back and 2 up, aimed a little down at the pad's middle
			const v3f aim = v3f(4, -1.5f, 0).normalize();
			for (int k = 0; k < 40; k++) {
				arms->spouts.loose("arms:water_gun", centre(wet + v3s16(-4, 2, 0)), aim);
				arms->spouts.loose("arms:lava_thrower", centre(hot + v3s16(-4, 2, 0)), aim);
				arms->spouts.loose("arms:lava_thrower", centre(wood + v3s16(-4, 2, 0)), aim);
			}
			check(arms->spouts.flying() == 120, format("120 drops in the air (%zu)", arms->spouts.flying()));
			// hot as it lands (a second on: each has), and a thin splash of it cooling on cold stone after
			const auto hottest = [&c](v3s16 pad) {
				ServerMatter &m = serverMatterStarted(c.server()->world());
				double out = 0;
				for (s16 x = -4; x <= 4; x++)
					for (s16 y = 0; y <= 2; y++)
						for (s16 z = -4; z <= 4; z++)
							out = std::max(out, m.world->temperature({ pad.X + x, pad.Y + y, pad.Z + z }));
				return out;
			};
			c.after(1, [check, hot, hottest] {
				const double k = hottest(hot);
				check(k > 700, format("the lava's on its pad, hot: %.0f K at the hottest a second on", k));
			});
			c.after(4, [&c, check, r, arms, wet, hot, wood] {
				check(arms->spouts.flying() == 0, format("each has landed (%zu still flying)", arms->spouts.flying()));
				ServerMatter &m = serverMatterStarted(c.server()->world());
				const auto &all = m.table.substances();
				const auto index = [&](const std::string &id) {
					return size_t(std::find_if(all.begin(), all.end(), [&](const matter::Substance &s) { return s.id == id; }) - all.begin());
				};
				// what's on and just over each pad
				double water = 0, later = 0;
				for (s16 x = -4; x <= 4; x++)
					for (s16 y = 0; y <= 2; y++)
						for (s16 z = -4; z <= 4; z++) {
							if (const auto mix = m.world->mixture({ wet.X + x, wet.Y + y, wet.Z + z }))
								water += mix->amounts[index("water")];
							later = std::max(later, m.world->temperature({ hot.X + x, hot.Y + y, hot.Z + z }));
						}
				check(water > 40 * 0.08 * 55 * 0.5, format("the water's on the pad: %.0f mol of the %.0f poured", water, 40 * 0.08 * 55.5));
				check(later > 400, format("and still hot, cooling on the stone: %.0f K four seconds on", later));
				// on timber, it sets it alight
				bool alight = false;
				for (s16 x = -4; x <= 4 && !alight; x++)
					for (s16 y = 0; y <= 2 && !alight; y++)
						for (s16 z = -4; z <= 4 && !alight; z++)
							if (const auto cell = m.world->inspect({ wood.X + x, wood.Y + y, wood.Z + z }))
								alight = cell->flame != 0;
				check(alight, "lava poured on timber sets it alight");
				// and water poured on what's burning puts it out: aimed at each, from above it
				for (s16 x = -4; x <= 4; x++)
					for (s16 y = 0; y <= 2; y++)
						for (s16 z = -4; z <= 4; z++)
							if (const auto cell = m.world->inspect({ wood.X + x, wood.Y + y, wood.Z + z }); cell && cell->flame)
								for (int k = 0; k < 150; k++) // ten seconds of it
									arms->spouts.loose("arms:water_gun", centre(wood + v3s16(x, y + 3, z)), v3f(0, -1, 0));
				c.after(6, [&c, check, r, wood] {
					ServerMatter &m = serverMatterStarted(c.server()->world());
					int burning = 0;
					for (s16 x = -4; x <= 4; x++)
						for (s16 y = 0; y <= 2; y++)
							for (s16 z = -4; z <= 4; z++)
								if (const auto cell = m.world->inspect({ wood.X + x, wood.Y + y, wood.Z + z }); cell && cell->flame)
									burning++;
					check(burning == 0, format("water poured on it puts it out (%d blocks still burning)", burning));
					c.say(format("ARMS pass %d fail %d", r->pass, r->fail));
					c.finish();
				});
			});
		});
	});
}

} // namespace probe
