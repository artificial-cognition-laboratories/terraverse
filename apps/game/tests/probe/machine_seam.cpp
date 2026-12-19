// Terraverse: the check's probe of a machine flown over a seam of the atlas (sprint 143:
// tests/checks/machine-seam.sh). The official monoplane is thrown east, high near the equator, over
// the ring's wrap at longitude 0: it must be carried to the far grid, never in seam nor stopped by it,
// going on as fast and the same way on the planet, as a walker does (seams.cpp).
#include "tests/probe/probe.h"

#include "src/server/server.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include <cmath>
#include <memory>

namespace probe {

namespace {

constexpr const char *PLANE = "vehicles:plane";
constexpr s64 HIGH = 200;    // its layer: well over the land, under the top
constexpr double BEFORE = 60; // blocks short of the seam it starts
constexpr float SPEED = 40;  // m/s, east
constexpr s16 WIDE = 112;    // nodes loaded round where it starts and where it's going: undriven, it
                             // waits at ground that isn't (physics::World's tiers)

struct Run
{
	int pass = 0, fail = 0;
	u16 id = 0;
	float clock = 0;
	bool in_seam = false, done = false;
	double last_lon = 0, start_lon = 0;
	bool backwards = false;
	bool jumped = false; // carried: moved far in storage in one step
	v3f was;
	float slowest = 1e9f;
};

} // namespace

void machineSeam(Context &c)
{
	auto r = std::make_shared<Run>();
	const auto check = [&c, r](bool ok, const std::string &what) {
		(ok ? r->pass : r->fail)++;
		c.say(std::string("SEAM ") + (ok ? "ok   " : "FAIL ") + what);
	};
	const double R = c.atlas().body(planet::Atlas::HOME).params().radius;
	// the ring's wrap, at longitude 0: where storage jumps (the segments either side lie at its two ends)
	const double seam = 0;
	const double lat = 40 / R; // clear of the equator's band seam, wings and all
	const v3s16 from = *c.atlasNode(lat, seam - BEFORE / R, HIGH), past = *c.atlasNode(lat, seam + BEFORE / R, HIGH);
	c.after(1, [&c, check, r, from, past, seam, R] {
		const auto box = [](v3s16 p) { return std::pair{ p - v3s16(WIDE, 80, WIDE), p + v3s16(WIDE, 16, WIDE) }; };
		const auto [a0, a1] = box(from);
		const auto [b0, b1] = box(past);
		c.emerge(a0, a1, [&c, check, r, from, past, b0, b1, seam, R] {
			c.emerge(b0, b1, [&c, check, r, from, past, seam, R] {
				for (const v3s16 p : { from, past })
					for (s16 x = -WIDE; x <= WIDE; x += 8)
						for (s16 z = -WIDE; z <= WIDE; z += 8)
							for (s16 y = -80; y <= 16; y += 8)
								c.keep(p + v3s16(x, y, z));
				workshop::Workshop &w = *c.server()->getWorkshop();
				r->id = w.stand(PLANE, from, 0, std::nullopt);
				r->start_lon = r->last_lon = std::remainder(c.place(from)->second, 2 * M_PI);
				c.after(0.5f, [&c, &w, check, r, seam, R] {
					// thrown east: which way that is in its grid, from the planet a block on
					const EntitySAO *e = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->id));
					const v3f p = e->getBasePosition() / BS;
					v3f east(0, 0, 0);
					for (const v3f d : { v3f(1, 0, 0), v3f(-1, 0, 0), v3f(0, 0, 1), v3f(0, 0, -1) })
						if (const auto there = c.place(floatToInt((p + d * 4) * BS, BS)); there && std::remainder(there->second - c.place(floatToInt(p * BS, BS))->second, 2 * M_PI) > 2 / R)
							east = d;
					check(east != v3f(0, 0, 0), "east found in its grid");
					w.motion().impulse(r->id, east * (*w.motion().mass(r->id) * SPEED * BS));
					c.eachStep([&c, &w, check, r, seam, R](float dtime) {
						if (r->done)
							return;
						const EntitySAO *e = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->id));
						if (!e)
							return;
						r->clock += dtime;
						const v3f at = e->getBasePosition() / BS;
						r->jumped |= r->clock > dtime && (at - r->was).getLength() > 50;
						r->was = at;
						const v3s16 n = floatToInt(e->getBasePosition(), BS);
						const auto here = c.place(n);
						if (!here) {
							r->in_seam = true;
						} else {
							const double lon = std::remainder(here->second, 2 * M_PI);
							r->backwards |= lon < r->last_lon - 3 / R;
							r->last_lon = lon;
						}
						if (r->clock > 0.3f)
							r->slowest = std::min(r->slowest, w.motion().velocity(r->id).value_or(v3f(0)).getLength() / BS);
						if (r->clock < 3.5f)
							return;
						r->done = true;
						check(r->jumped, "carried to the far grid");
						check(!r->in_seam, "never in seam");
						check(!r->backwards, "never thrown back west");
						check(r->last_lon > seam + 20 / R, format("past the seam: %.0f blocks", (r->last_lon - seam) * R));
						check(r->slowest > SPEED * 0.7f, format("kept its pace: slowest %.1f m/s", r->slowest));
						c.say(format("SEAM pass %d failed %d", r->pass, r->fail));
						c.finish();
					});
				});
			});
		});
	});
}

} // namespace probe
