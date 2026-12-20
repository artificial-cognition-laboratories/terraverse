// Terraverse: the check's probe of creatures (sprint 177: apps/game/tests/checks/creatures.sh), on a live
// server: an egg hatches one where it's placed, it wanders and stays on its feet, it's saved as itself, and
// punched it runs, and dies.
#include "tests/probe/probe.h"

#include "src/server/server.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include <memory>

namespace probe {

namespace {

struct Run
{
	int pass = 0, fail = 0;
	EntitySAO *deer = nullptr;
	v3f hatched;
	float lowest = 1e9f, highest = -1e9f, farthest = 0;
};

// The creatures round p.
std::vector<EntitySAO *> creaturesNear(Context &c, v3s16 p, float radius)
{
	std::vector<ServerActiveObject *> near;
	c.env().getObjectsInsideRadius(near, intToFloat(p, BS), radius * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
				static_cast<EntitySAO *>(o)->getName() == creatures::KIND;
	});
	std::vector<EntitySAO *> out;
	for (ServerActiveObject *o : near)
		out.push_back(static_cast<EntitySAO *>(o));
	return out;
}

} // namespace

void creaturesProbe(Context &c)
{
	auto r = std::make_shared<Run>();
	const auto check = [&c, r](bool ok, const std::string &what) {
		(ok ? r->pass : r->fail)++;
		c.say(std::string("CREATURES ") + (ok ? "ok   " : "FAIL ") + what);
	};
	const auto done = [&c, r] {
		c.say(format("CREATURES pass %d fail %d", r->pass, r->fail));
		c.finish();
	};
	const v3s16 O(0, 10, 0);
	constexpr s16 FIELD = 14;
	c.after(1, [&c, check, done, r, O] {
		c.emerge(O - v3s16(FIELD + 2, 4, FIELD + 2), O + v3s16(FIELD + 2, 8, FIELD + 2), [&c, check, done, r, O] {
			for (s16 x = -FIELD; x <= FIELD; x += 8)
				for (s16 y = -4; y <= 8; y += 8)
					for (s16 z = -FIELD; z <= FIELD; z += 8)
						c.keep(O + v3s16(x, y, z));
			// a stone floor walled round, open above
			for (s16 x = -FIELD; x <= FIELD; x++)
				for (s16 z = -FIELD; z <= FIELD; z++) {
					const bool wall = std::abs(x) == FIELD || std::abs(z) == FIELD;
					c.set(O + v3s16(x, -1, z), "core:stone");
					for (s16 y = 0; y <= 6; y++)
						c.set(O + v3s16(x, y, z), wall && y < 3 ? "core:stone" : "air");
				}

			Server *server = c.server();
			const creatures::Creatures *all = server->terra().creatures.get();
			check(all && all->species("fauna:deer") && all->species("fauna:crow"), "the fauna mod's species are the game's: fauna:deer, fauna:crow");
			if (!all)
				return done();
			check(server->idef()->isKnown("fauna:deer_egg") && server->idef()->isKnown("fauna:crow_egg"),
					"each has an egg: fauna:deer_egg, fauna:crow_egg");
			check(all->hatches("fauna:deer_egg") == std::optional<std::string>("fauna:deer") && !all->hatches("core:stone"),
					"an egg hatches its species, and a stone nothing");
			// the first enemies (sprint 179): two-legged, and hostile; what had no temper, shy
			const creatures::Species *zombie = all->species("fauna:zombie"), *skeleton = all->species("fauna:skeleton");
			check(zombie && skeleton && zombie->body.creature.plan == fauna::Plan::Biped,
					"the fauna mod's zombie and skeleton are the game's, on two legs");
			check(zombie && zombie->temper == creatures::Temper::Hostile && all->species("fauna:deer")->temper == creatures::Temper::Shy,
					"a zombie's hostile, a deer shy");

			// an egg placed on the floor hatches a deer standing on it
			ItemStack egg("fauna:deer_egg", 3, 0, server->idef());
			const PointedThing floor(O + v3s16(0, -1, 0), O, O + v3s16(0, -1, 0), v3f(0, -0.5f, 0), v3f(0, 1, 0), 0, 1, PointabilityType::POINTABLE);
			const bool placed = interact::place(server->world(), nullptr, egg, floor);
			check(placed, "an egg placed on the floor hatches");
			check(egg.count == 2, format("and is used up (%u left of 3)", egg.count));
			const auto found = creaturesNear(c, O, 2);
			check(found.size() == 1, format("one creature is there (%zu)", found.size()));
			if (found.size() != 1)
				return done();
			r->deer = found.front();
			r->hatched = r->deer->getBasePosition() / BS;
			const ObjectProperties &p = r->deer->properties();
			bool whole = false;
			try {
				whole = creatures::specimen::fromLine(p.creature).preset == "deer";
			} catch (const std::runtime_error &) {
			}
			check(p.visual == OBJECTVISUAL_CREATURE && whole, "drawn as a creature, its body a deer's, whole");
			check(r->deer->getHP() >= 5 && r->deer->getHP() <= 20, format("with a deer's health: %u", r->deer->getHP()));

			// left a while, it wanders and stays on its feet on the floor
			for (int s = 1; s <= 40; s++)
				c.after(0.5f * s, [r] {
					if (!r->deer || r->deer->isGone())
						return;
					const v3f at = r->deer->getBasePosition() / BS;
					r->lowest = std::min(r->lowest, at.Y);
					r->highest = std::max(r->highest, at.Y);
					r->farthest = std::max(r->farthest, v3f(at.X - r->hatched.X, 0, at.Z - r->hatched.Z).getLength());
				});
			c.after(20.5f, [&c, check, done, r, O] {
				check(!r->deer->isGone(), "it's still there after 20 s");
				check(r->farthest > 1, format("it wandered: %.1f m at most from where it hatched", r->farthest));
				check(r->lowest > O.Y - 0.6f && r->highest < O.Y + 0.2f,
						format("on its feet on the floor all along: its feet %.2f .. %.2f m over it", r->lowest - (O.Y - 0.5f), r->highest - (O.Y - 0.5f)));
				std::string saved;
				r->deer->getStaticData(&saved);
				check(saved.find("fauna:deer") != std::string::npos && saved.find("seed") != std::string::npos, "it's saved as itself (its species and seed)");
				// punched by a stick-like hand, it loses health and runs; punched enough, it's gone
				const ToolCapabilities hand(1.0f, 1, ToolGCMap(), DamageGroup{ { "fleshy", 3 } });
				const v3f before = r->deer->getBasePosition();
				const u16 hp = r->deer->getHP();
				r->deer->punch(v3f(1, 0, 0), hand, nullptr, 10, 0);
				check(r->deer->getHP() == hp - 3, format("punched, it's hurt: %u to %u", hp, r->deer->getHP()));
				c.after(2, [&c, check, done, r, before, hand] {
					const float ran = (r->deer->getBasePosition() - before).getLength() / BS;
					check(ran > 3, format("and runs: %.1f m in 2 s", ran));
					for (int i = 0; i < 20 && !r->deer->isGone(); i++)
						r->deer->punch(v3f(1, 0, 0), hand, nullptr, 10, 0);
					check(r->deer->isGone(), "punched enough, it's gone");
					r->deer = nullptr;
					done();
				});
			});
		});
	});
}

} // namespace probe
