// Terraverse: the check's probe of magic (sprints 184: tests/checks/magic.sh). High over spawn, in clear air: the
// official magic mod's spells are spells, each playing effects a mod declared. A frost nova chills a pool of water
// below freezing and leaves what's out of reach; a fireball brings wood past catching; a glacial cascade chills
// water all along its line; a meteor and a firestorm come down and burn what they land on; lightning finds the
// creatures before it, one after another. And casting often stays cheap for the server.
#include "tests/probe/probe.h"

#include "library/universe/matter/sandbox/sandbox.h"
#include "src/server/server.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/magic/magic.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/terra.h"
#include <chrono>
#include <memory>

namespace probe {

namespace {

constexpr s16 UP = 40; // nodes over spawn: clear air round it

struct Run
{
	int pass = 0, fail = 0;
	std::vector<EntitySAO *> deer; // what the lightning's cast at
	std::vector<u16> healthy;      // each one's health before
};

double kelvin(Server *server, v3s16 p)
{
	return serverMatterStarted(server->world()).world->temperature(sandbox::Pos{ p.X, p.Y, p.Z });
}

void fill(Context &c, v3s16 lo, v3s16 hi, const std::string &name)
{
	for (s16 y = lo.Y; y <= hi.Y; y++)
		for (s16 z = lo.Z; z <= hi.Z; z++)
			for (s16 x = lo.X; x <= hi.X; x++)
				c.set(v3s16(x, y, z), name);
}

v3f f(v3s16 p) { return v3f(p.X, p.Y, p.Z); }

} // namespace

void magicProbe(Context &c)
{
	auto r = std::make_shared<Run>();
	const auto check = [&c, r](bool ok, const std::string &what) {
		(ok ? r->pass : r->fail)++;
		c.say(std::string("MAGIC ") + (ok ? "ok   " : "FAIL ") + what);
	};
	const auto done = [&c, r] {
		c.say(format("MAGIC pass %d fail %d", r->pass, r->fail));
		c.finish();
	};
	const v3s16 at = c.spawn() + v3s16(0, UP, 0);
	const v3s16 lo = at - v3s16(40, 12, 40), hi = at + v3s16(40, 12, 40);
	c.after(1, [&c, check, done, r, at, lo, hi] {
		c.emerge(lo, hi, [&c, check, done, r, at] {
			c.follow(at, 40);
			magic::Magic *magic = c.server()->terra().magic.get();
			check(magic != nullptr, "magic is running");
			if (!magic)
				return done();
			const auto &spells = magic->spells();
			check(spells.size() == 8, format("the magic mod's eight items are spells (%zu)", spells.size()));

			// frost on water: a pool on stone, the nova landing in it
			const v3s16 pool = at + v3s16(-10, 0, 0);
			fill(c, pool + v3s16(-2, -1, -2), pool + v3s16(2, -1, 2), "core:stone");
			fill(c, pool + v3s16(-2, 0, -2), pool + v3s16(2, 0, 2), "core:water_source");
			const v3s16 far = pool + v3s16(8, 0, 0); // out of its reach (5)
			c.set(far + v3s16(0, -1, 0), "core:stone");
			c.set(far, "core:water_source");
			const double before = kelvin(c.server(), pool), far_before = kelvin(c.server(), far);
			check(magic->strike("magic:staff_of_the_long_winter", v3f(pool.X, pool.Y + 0.5f, pool.Z), v3f(0, 1, 0)), "the staff's nova lands");
			const double after = kelvin(c.server(), pool + v3s16(1, 0, 1));
			check(after < 273.15 && after < before, format("the water it reaches is chilled below freezing: %.0f K, from %.0f", after, before));
			check(kelvin(c.server(), far) == far_before, format("water out of its reach isn't: %.0f K", kelvin(c.server(), far)));

			// fire on wood
			const v3s16 wood = at + v3s16(10, 0, 0);
			c.set(wood, "core:log");
			check(magic->strike("magic:emberwake", v3f(wood.X - 0.6f, wood.Y, wood.Z), v3f(1, 0, 0)), "Emberwake's fireball lands");
			check(kelvin(c.server(), wood) >= 1200, format("the wood it lands on is brought past catching: %.0f K", kelvin(c.server(), wood)));
			check(!magic->strike("arms:pistol", f(at), v3f(1, 0, 0)), "a gun isn't a spell");

			// what casting costs the server: a staff's nova on solid ground, ten times
			fill(c, at + v3s16(-6, -6, 6), at + v3s16(6, -1, 18), "core:stone");
			const auto t0 = std::chrono::steady_clock::now();
			for (int k = 0; k < 10; k++)
				magic->strike("magic:staff_of_the_long_winter", v3f(at.X, at.Y, at.Z + 12), v3f(0, 1, 0));
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 10;
			const size_t awake = serverMatterStarted(c.server()->world()).world->awakeCount();
			const auto t1 = std::chrono::steady_clock::now();
			serverMatterStarted(c.server()->world()).world->step(0.1);
			const double step = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
			check(ms < 2 && step < 5, format("a nova on the ground costs the server %.2f ms, and the matter's step after %.2f ms (%zu blocks awake)", ms, step, awake));

			// a glacial cascade along a channel of water: a floor of stone, water on it, cast from its start along it
			const v3s16 channel = at + v3s16(-12, 0, -20);
			fill(c, channel + v3s16(0, -1, -1), channel + v3s16(12, -1, 1), "core:stone");
			fill(c, channel + v3s16(1, 0, -1), channel + v3s16(12, 0, 1), "core:water_source");
			check(magic->cast("magic:shard_of_the_glacier", f(channel) + v3f(0, 0.5f, 0), f(channel) + v3f(0, 2, 0), v3f(1, 0, 0)),
				"the shard's cascade is cast");

			// a meteor and a firestorm on logs on a stone floor, cast at them from beside
			const v3s16 target = at + v3s16(20, 0, 20);
			fill(c, target + v3s16(-8, -1, -8), target + v3s16(8, -1, 8), "core:stone");
			c.set(target, "core:log");
			const v3s16 storm = at + v3s16(-20, 0, 20);
			fill(c, storm + v3s16(-8, -1, -8), storm + v3s16(8, -1, 8), "core:stone");
			c.set(storm, "core:log");
			const auto from = [](v3s16 t) { return f(t) + v3f(-10, 4, 0); };
			magic->cast("magic:heart_of_the_falling_star", from(target), from(target), (f(target) - from(target)).normalize());
			magic->cast("magic:tome_of_cinders", from(storm), from(storm), (f(storm) - from(storm)).normalize());

			// three deer in a row, and lightning cast at the first
			const v3s16 herd = at + v3s16(0, 0, -36);
			fill(c, herd + v3s16(-12, -1, -3), herd + v3s16(12, -1, 3), "core:stone");
			for (int k = 0; k < 3; k++) {
				EntitySAO *deer = creatures::Creatures::hatch(c.env(), "fauna:deer", f(herd + v3s16(k * 5, 0, 0)) * BS, 0, creatures::Origin::Egg);
				if (deer) {
					r->deer.push_back(deer);
					r->healthy.push_back(deer->getHP());
				}
			}
			check(r->deer.size() == 3, format("three deer to strike (%zu)", r->deer.size()));
			const v3f caster = f(herd) + v3f(-8, 1, 0);
			magic->cast("magic:stormcaller", caster, caster, (f(herd) + v3f(0, 0.8f, 0) - caster).normalize());
			int struck = 0;
			for (size_t k = 0; k < r->deer.size(); k++)
				struck += !r->deer[k]->isGone() && r->deer[k]->getHP() < r->healthy[k];
			check(struck == (int)r->deer.size(), format("lightning jumps from one deer to the next: %d of %zu struck", struck, r->deer.size()));

			// what's put off and what falls, a few seconds on
			c.after(6, [&c, check, done, magic, channel, target, storm] {
				int frozen = 0;
				std::string seen;
				for (s16 x = 2; x <= 10; x += 2) {
					const double k = kelvin(c.server(), channel + v3s16(x, 0, 0));
					const std::string node = c.node(channel + v3s16(x, 0, 0));
					frozen += k < 273.5 || node.find("ice") != std::string::npos;
					seen += format(" %s %.0f K", node.c_str(), k);
				}
				c.say("MAGIC seen" + seen);
				check(frozen >= 4, format("the cascade chills the water all along its line: %d of 5 places below freezing", frozen));
				check(magic->busy() == 0, format("every cast has landed (%zu still busy)", magic->busy()));
				check(kelvin(c.server(), target) >= 1000, format("the meteor burns the log it lands on: %.0f K", kelvin(c.server(), target)));
				check(kelvin(c.server(), storm) >= 1000, format("the firestorm burns the log at its middle: %.0f K", kelvin(c.server(), storm)));
				done();
			});
		});
	});
}

} // namespace probe
