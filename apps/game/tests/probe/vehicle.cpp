// Terraverse: the check's probe of a mod's machine (sprint 142: tests/checks/vehicle.sh), on a
// live server: the official buggy stood on the ground as creative stands it, settling level on
// its springs, then driven: away, round a corner and to a stop; another over rough ground and up a hill;
// and a third straight up a ramp of 30°.
#include "tests/probe/probe.h"

#include "library/universe/form/shape/shape.h"
#include "src/server/server.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/items/part.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/sim/machines/piece/frame.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace probe {

namespace {

struct Run
{
	int pass = 0, fail = 0;
	u16 id = 0, rough = 0, steep = 0; // the one on the flat, the one on the lane, the one on the ramp
	physics::Drive drive;
	float fastest = 0, tipped = 1; // its up's least y, so far
	v3f from;
	float stood = 0; // its height as it was put down
	float clock = 0, forty = 0, slid = 0, slid_for = 0; // s since it set off, s to 40 km/h, the most a tyre slid (m/s), s over 1 m/s
	bool off = false;       // setting off
	bool stopping = false;  // on the foot brake, from where and how fast
	v3f stop_from;
	float stop_pace = 0;
};

// A lane ahead from z = 8 (sixteenths of a metre): bumps of up to 3, then a hill of 1 in 4 from
// z = 24 to a flat top 4 nodes up at z = 40.
int lane(int x, int z)
{
	if (z < 24 * 16)
		return z < 8 * 16 ? 0 : ((x / 8 * 7 + z / 8 * 5) % 11 + 11) % 4;
	return std::min((z - 24 * 16) / 4, 4 * 16);
}

void layLane(Context &c, v3s16 at, s16 half, int (*height)(int x, int z))
{
	for (s16 z = 0; z <= 70; z++)
		for (s16 x = -half; x <= half; x++)
			for (s16 y = 0; y < 5; y++) {
				shape::Shape cut;
				for (int i = 0; i < 16; i++)
					for (int k = 0; k < 16; k++)
						for (int j = 0; j < 16 && y * 16 + j < height(x * 16 + i, z * 16 + k); j++)
							cut.set(v3s16(i, j, k), true);
				if (cut.empty())
					continue;
				c.set(at + v3s16(x, y, z), "core:stone");
				c.env().getMap().setShape(at + v3s16(x, y, z), cut);
			}
}
// A ramp just ahead, from z = 2 (sixteenths of a metre), so it's climbed from a standstill, not
// rushed: up at 30° to a flat top 6 nodes up.
constexpr int RAMP_FROM = 2;
int ramp(int, int z)
{
	constexpr float RISE = 0.57735f; // tan 30°
	return z < RAMP_FROM * 16 ? 0 : std::min((int)((z - RAMP_FROM * 16) * RISE), 6 * 16);
}

// What's driven: PROBE_MACHINE, else the first.
struct Tried
{
	const char *name, *frame;
	float mass; // kg, its parts' sum
	size_t parts;
};
constexpr Tried TRIED[] = {
	{ "vehicles:buggy", "vehicles:buggy_frame", 443, 11 },
	{ "vehicles:buggy2", "vehicles:buggy2_frame", 539, 12 },
};

const Tried &asked()
{
	const char *name = std::getenv("PROBE_MACHINE");
	if (!name)
		return TRIED[0];
	for (const Tried &t : TRIED)
		if (std::string(t.name) == name)
			return t;
	throw BaseException(std::string("PROBE_MACHINE: not one this tries: ") + name);
}

} // namespace

void vehicle(Context &c)
{
	static const Tried &tried = asked();
	auto r = std::make_shared<Run>();
	const auto check = [&c, r](bool ok, const std::string &what) {
		(ok ? r->pass : r->fail)++;
		c.say(std::string("VEHICLE ") + (ok ? "ok   " : "FAIL ") + what);
	};
	constexpr s16 HALF = 72;
	const v3s16 O(0, 10, 0);
	c.after(1, [&c, check, r, O] {
		c.emerge(O - v3s16(HALF, 4, HALF), O + v3s16(HALF, 12, HALF), [&c, check, r, O] {
			for (s16 x = -HALF; x <= HALF; x += 8)
				for (s16 z = -HALF; z <= HALF; z += 8)
					for (s16 y = -4; y <= 12; y += 8)
						c.keep(O + v3s16(x, y, z));
			for (s16 x = -HALF; x <= HALF; x++)
				for (s16 z = -HALF; z <= HALF; z++)
					c.set(O + v3s16(x, -1, z), "core:stone");
			workshop::Workshop &w = *c.server()->getWorkshop();
			const auto car = [&c, r]() -> EntitySAO * { return dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->id)); };
			r->id = w.stand(tried.name, O - v3s16(0, 0, 60), 0, std::nullopt);
			const v3s16 R = O - v3s16(40, 0, 0);
			layLane(c, R, 5, lane);
			r->rough = w.stand(tried.name, R, 0, std::nullopt);
			const v3s16 S = O - v3s16(60, 0, 0); // (left of the rough lane: the first turns right)
			layLane(c, S, 5, ramp);
			r->steep = w.stand(tried.name, S, 0, std::nullopt);
			const ItemDefinition &frame = c.server()->idef()->get(tried.frame);
			c.say(format("VEHICLE note the frame is %zu boxes", parts::boxes(*frame.part, *frame.voxels).size()));
			if (EntitySAO *e = car())
				r->stood = e->getBasePosition().Y / BS;
			c.eachStep([&w, car, r](float) {
				EntitySAO *e = car();
				if (!e)
					return;
				v3f up(0, 1, 0);
				up = piece::frame(v3f(0), e->getRotation()).rotateAndScaleVect(up);
				r->tipped = std::min(r->tipped, up.Y);
				if (const std::optional<v3f> v = w.motion().velocity(r->id))
					r->fastest = std::max(r->fastest, v->getLength() / BS);
			});
			// how it sets off
			c.eachStep([&w, r](float dtime) {
				if (!r->off)
					return;
				r->clock += dtime;
				if (!r->forty && r->fastest > 40 / 3.6f)
					r->forty = r->clock;
				float most = 0;
				for (const workshop::Motion::WheelOn &k : w.motion().wheelsOn())
					if (k.object == r->id)
						most = std::max(most, std::fabs(k.contact.slide));
				r->slid = std::max(r->slid, most);
				r->slid_for += most > 1 ? dtime : 0;
			});
			c.after(4, [&c, check, r, car, &w] {
				EntitySAO *e = car();
				check(e, "it's there");
				if (!e)
					return c.finish();
				const std::optional<float> mass = w.motion().mass(r->id);
				check(mass && std::fabs(*mass - tried.mass) < 2, format("it weighs what its parts do, %.0f kg (%.1f)", tried.mass, mass.value_or(0)));
				check(w.motion().seat(r->id).has_value(), "it has a seat");
				const float speed = w.motion().velocity(r->id).value_or(v3f(99)).getLength() / BS;
				check(speed < 0.1f, format("it settles (%.2f m/s)", speed));
				// (asleep, physics gives no contacts: how high it rides says its wheels hold it up)
				const float sank = r->stood - e->getBasePosition().Y / BS;
				check(std::fabs(sank) < 0.12f, format("riding as high as it was designed (%.3f lower than stood)", sank));
				check(r->tipped > 0.98f, format("level (%.3f)", r->tipped));
				r->from = e->getBasePosition() / BS;
				r->fastest = 0;
				r->off = true;
				w.motion().drive(*e, 1, physics::Drive{ 1, 0, 0 });
				if (auto *o = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->rough)))
					w.motion().drive(*o, 2, physics::Drive{ 0.6f, 0, 0 });
				if (auto *o = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->steep)))
					w.motion().drive(*o, 3, physics::Drive{ 1, 0, 0 });
			});
			// the hill's top, within 12 s
			auto topped = std::make_shared<bool>(false);
			auto took = std::make_shared<float>(0);
			auto least = std::make_shared<float>(1);
			c.eachStep([&c, &w, r, topped, took, least, O](float dtime) {
				auto *o = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->rough));
				if (!o || *topped)
					return;
				v3f up(0, 1, 0);
				up = piece::frame(v3f(0), o->getRotation()).rotateAndScaleVect(up);
				*least = std::min(*least, up.Y);
				if (w.motion().driver(*o))
					*took += dtime;
				const v3f p = o->getBasePosition() / BS;
				if (p.Z > 42 && p.Y > O.Y + 3.5f) {
					*topped = true;
					w.motion().drive(*o, 2, physics::Drive{ 0, 0, 1 });
				} else if (w.motion().driver(*o)) {
					// its driver holds the lane's middle: bumps nudge it aside, and the lane's edge is a drop
					v3f ahead(0, 0, 1);
					ahead = piece::frame(v3f(0), o->getRotation()).rotateAndScaleVect(ahead);
					const float aside = p.X - (O.X - 40);
					w.motion().drive(*o, 2, physics::Drive{ 0.6f, std::clamp(-aside * 0.15f - ahead.X * 1.5f, -1.f, 1.f), 0 });
				}
			});
			// the ramp's top, full throttle from a standstill at its foot: how slow it got on the way up
			auto up = std::make_shared<bool>(false);
			auto climb = std::make_shared<float>(0);
			auto crawl = std::make_shared<float>(99);
			auto over = std::make_shared<float>(0);
			c.eachStep([&c, &w, r, up, climb, crawl, over, O](float dtime) {
				auto *o = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->steep));
				if (!o || *up || !w.motion().driver(*o))
					return;
				*climb += dtime;
				const v3f p = o->getBasePosition() / BS;
				// on the slope, all of it on it, till it's near the top (the floor's top is O.Y - 0.5)
				if (p.Y > O.Y + 1 && p.Y < O.Y + 4.5f)
					*crawl = std::min(*crawl, w.motion().velocity(r->steep).value_or(v3f(0)).getLength() / BS);
				if (p.Y > O.Y + 5 && p.Z > O.Z + RAMP_FROM + 11) {
					*up = true;
					*over = w.motion().velocity(r->steep).value_or(v3f(0)).getLength() / BS;
					w.motion().drive(*o, 3, physics::Drive{ 0, 0, 1 });
				} else {
					v3f ahead(0, 0, 1);
					ahead = piece::frame(v3f(0), o->getRotation()).rotateAndScaleVect(ahead);
					const float aside = p.X - (O.X - 60);
					w.motion().drive(*o, 3, physics::Drive{ 1, std::clamp(-aside * 0.15f - ahead.X * 1.5f, -1.f, 1.f), 0 });
				}
			});
			c.after(16, [&c, check, r, topped, took, least, up, climb, crawl, over] {
				auto *s = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->steep));
				const v3f q = s ? s->getBasePosition() / BS : v3f(0);
				check(*up, format("straight up a ramp of 30° (%.1f s; it's at %.1f, %.1f, %.1f)", *climb, q.X, q.Y, q.Z));
				c.say(format("VEHICLE note on the 30° ramp it went no slower than %.1f m/s, and topped it at %.1f", *crawl, *over));
				auto *o = dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->rough));
				const v3f p = o ? o->getBasePosition() / BS : v3f(0);
				check(*topped, format("over rough ground and up a hill of 1 in 4 (%.1f s; it's at %.1f, %.1f, %.1f)", *took, p.X, p.Y, p.Z));
				check(*least > 0.7f, format("without going over (%.3f)", *least));
				c.say(format("VEHICLE pass %d fail %d", r->pass, r->fail));
				c.finish();
			});
			c.after(7, [&c, check, r, car, &w] {
				EntitySAO *e = car();
				if (!e) {
					check(false, "it's still there");
					return c.finish();
				}
				r->off = false;
				c.say(format("VEHICLE note away: 40 km/h in %.2f s (0: never in 3), tyres slid %.1f m/s at most, over 1 m/s for %.2f s", r->forty, r->slid, r->slid_for));
				const std::vector<workshop::Motion::WheelOn> on = w.motion().wheelsOn();
				check(std::count_if(on.begin(), on.end(), [&](const workshop::Motion::WheelOn &k) { return k.object == r->id; }) == 4,
						"on four wheels at speed");
				const v3f went = e->getBasePosition() / BS - r->from;
				check(went.Z > 15 && std::fabs(went.X) < 2, format("it goes ahead, the way it faces (%.1f ahead, %.1f aside in 3 s)", went.Z, went.X));
				check(r->fastest > 8, format("it's quick (%.1f m/s)", r->fastest));
				check(r->slid_for < 0.1f, format("without spinning its wheels (over 1 m/s for %.2f s)", r->slid_for));
				check(r->forty > 0 && r->forty < 2.9f, format("40 km/h in %.2f s", r->forty));
				r->tipped = 1;
				w.motion().drive(*e, 1, physics::Drive{ 1, 1, 0 }); // all of it at once
			});
			c.after(9, [&c, check, r, car, &w] {
				EntitySAO *e = car();
				if (!e) {
					check(false, "it's still there");
					return c.finish();
				}
				v3f ahead(0, 0, 1);
				ahead = piece::frame(v3f(0), e->getRotation()).rotateAndScaleVect(ahead);
				check(ahead.X > 0.3f || ahead.Z < 0, format("D turns it right (it faces %.2f, %.2f)", ahead.X, ahead.Z));
				check(r->tipped > 0.9f, format("without tipping (%.3f)", r->tipped));
				r->stopping = true;
				r->stop_from = e->getBasePosition() / BS;
				r->stop_pace = w.motion().velocity(r->id).value_or(v3f(0)).getLength() / BS;
				c.eachStep([&w, car, r](float) {
					EntitySAO *on = car();
					if (!on || !r->stopping)
						return;
					const bool rolls = w.motion().velocity(r->id).value_or(v3f(0)).getLength() / BS > 1;
					w.motion().drive(*on, 1, physics::Drive{ rolls ? -1.f : 0.f, 0, 0 });
					if (rolls)
						return;
					r->stopping = false;
					r->stop_from -= on->getBasePosition() / BS;
				});
			});
			c.after(15, [&c, check, r, car, &w] {
				const float speed = w.motion().velocity(r->id).value_or(v3f(99)).getLength() / BS;
				check(speed < 0.3f && !r->stopping, format("S stops it (%.2f m/s)", speed));
				const float far = r->stop_from.getLength(), most = r->stop_pace * r->stop_pace / (2 * 6) + 3; // at 6 m/s², and the pedal's moment
				check(far < most, format("from %.1f m/s in %.1f m (%.1f at most)", r->stop_pace, far, most));
				EntitySAO *e = car();
				if (!e) {
					check(false, "it's still there");
					return c.finish();
				}
				const std::string was = e->accessObjectProperties()->piece;
				piece::Machine m(c.server());
				m.read(was);
				check(m.parts().size() == tried.parts && m.write() == was, "it's kept as it was through its text");
			});
		});
	});
}

} // namespace probe
