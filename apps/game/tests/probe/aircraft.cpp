// Terraverse: the check's probe of a mod's aircraft (sprint 143: tests/checks/aircraft.sh), on a live
// server: the official monoplane stood on a runway as creative stands it, its balance read, then
// flown by a simple autopilot: the throttle open, held straight down the runway, the stick pulled at
// flying speed, climbed away wings level; then rolled each way, pitched, and stalled.
#include "tests/probe/probe.h"

#include "library/universe/physics/physics.h"
#include "src/server/server.h"
#include "src/engine/runtime/sim/machines/piece/frame.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace probe {

namespace {

constexpr s16 WIDE = 15;   // nodes of runway either side
constexpr float SITS = 15; // s its pilot sits in it before opening the throttle
constexpr float PI_F = 3.14159265f;

enum class Pushed { Propeller, Jet };

// Each aircraft the check flies (sprint 144): what it is, and what's asked of it.
struct Type
{
	const char *machine;
	Pushed by;
	s16 runway, corridor; // nodes of runway ahead, and kept loaded ahead
	s16 aside, above;     // and kept loaded either side, and up
	float rotate;         // m/s: the stick pulled back
	float flown;          // s from opening the throttle that it's judged by, if it hasn't flown it all
	float fastest;        // m/s: no faster than it's meant to go
	float pull;           // how far back the stick's pulled, a second (fast, a little is a lot)
};
constexpr Type MONOPLANE{ "vehicles:plane", Pushed::Propeller, 500, 1400, 48, 160, 27, 120, 90, 1 };
constexpr Type SABRE{ "vehicles:sabre", Pushed::Jet, 2500, 6000, 32, 240, 65, 400, 320, 0.6f };

// What the autopilot's doing.
enum class Doing { Waiting, Rolling, Climbing, RollingRight, Levelling, RollingLeft, Steadying, Pitching, Stalling, Done };

struct Run
{
	int pass = 0, fail = 0;
	u16 id = 0;
	Doing doing = Doing::Waiting;
	float clock = 0, since = 0;       // s since it set off; since this began
	float ground = 0;                 // the runway's top, nodes
	float lifted_at = 0, lifted_after = 0; // where along it and when its wheels left (after it set off)
	float highest = 0, fastest = 0;
	float bank = 0, pitch = 0;        // as it is now (radians; its right wing down, its nose up)
	float banked[2] = { 0, 0 };       // rolled each way: most bank, right then left
	float pitched = 0, pitched_from = 0; // pulled: most pitch, and what it was before
	float stall_lost = 0;             // height it lost stalling, from where it began
	float stall_from = 0;
	float stalled_at = -1;            // s into the stall when the stick went back: after it had slowed
	bool recovered = false;
	physics::Drive drive;
	bool tipped = false;
	bool judged = false;
};

float clamp1(float v) { return std::clamp(v, -1.f, 1.f); }

} // namespace

void fly(Context &c, const Type &t)
{
	auto r = std::make_shared<Run>();
	const auto check = [&c, r](bool ok, const std::string &what) {
		(ok ? r->pass : r->fail)++;
		c.say(std::string("AIRCRAFT ") + (ok ? "ok   " : "FAIL ") + what);
	};
	const v3s16 O(0, 10, 0);
	c.after(1, [&c, check, r, O, &t] {
		c.emerge(O - v3s16(t.aside, 4, 40), O + v3s16(t.aside, t.above, t.corridor), [&c, check, r, O, &t] {
			// the runway kept, and round it as it flies (follow, each step)
			for (s16 x = -t.aside; x <= t.aside; x += 8)
				for (s16 z = -40; z <= t.runway; z += 8)
					for (s16 y = -4; y <= 16; y += 8)
						c.keep(O + v3s16(x, y, z));
			for (s16 x = -WIDE; x <= WIDE; x++)
				for (s16 z = -30; z <= t.runway; z++)
					c.set(O + v3s16(x, -1, z), "core:stone");
			r->ground = O.Y - 0.5f;
			workshop::Workshop &w = *c.server()->getWorkshop();
			r->id = w.stand(t.machine, O, 0, std::nullopt);
			const auto plane = [&c, r]() -> EntitySAO * { return dynamic_cast<EntitySAO *>(c.env().getActiveObject(r->id)); };

			const auto judge = [&c, check, r, &t] {
				r->judged = true;
				check(r->lifted_after > 0, format("it takes off (after %.1f s, %.0f m down the runway)", r->lifted_after, r->lifted_at));
				check(r->lifted_at > 0 && r->lifted_at < t.runway, "within the runway");
				check(r->highest > 30, format("it climbs (%.0f m at most)", r->highest));
				check(r->fastest < t.fastest, format("no faster than it's meant to be (%.1f m/s at most)", r->fastest));
				check(r->banked[0] > 0.35f, format("the stick to the right rolls it right (%.0f°)", r->banked[0] * 180 / PI_F));
				check(r->banked[1] < -0.35f, format("to the left, left (%.0f°)", r->banked[1] * 180 / PI_F));
				check(r->pitched - r->pitched_from > 0.15f, format("pulled back a second, its nose comes up (%.0f°)", (r->pitched - r->pitched_from) * 180 / PI_F));
				check(r->stall_lost > 3, format("with no power and the stick held back, it stalls (lost %.0f m)", r->stall_lost));
				check(r->recovered, "pushed, it flies again");
				check(!r->tipped, "it never went over");
				c.say(format("AIRCRAFT pass %d fail %d", r->pass, r->fail));
				c.finish();
			};

			// how it sits and what it's doing, every step
			c.eachStep([&c, &w, plane, r, &t, judge](float dtime) {
				EntitySAO *e = plane();
				if (!e)
					return;
				c.follow(floatToInt(e->getBasePosition(), BS), 40);
				const core::matrix4 turn = piece::frame(v3f(0), e->getRotation());
				const v3f nose = turn.rotateAndScaleVect(v3f(0, 0, 1)), right = turn.rotateAndScaleVect(v3f(1, 0, 0));
				r->pitch = std::asin(std::clamp(nose.Y, -1.f, 1.f));
				r->bank = -std::asin(std::clamp(right.Y, -1.f, 1.f));
				r->tipped |= turn.rotateAndScaleVect(v3f(0, 1, 0)).Y < 0;
				const v3f p = e->getBasePosition() / BS;
				const float height = p.Y - r->ground;
				const float pace = w.motion().velocity(r->id).value_or(v3f(0)).getLength() / BS;
				if (r->doing == Doing::Done && !r->judged)
					judge();
				if (r->doing == Doing::Waiting || r->doing == Doing::Done)
					return;
				r->clock += dtime;
				r->since += dtime;
				r->highest = std::max(r->highest, height);
				r->fastest = std::max(r->fastest, pace);
				physics::Drive &d = r->drive;
				d.throttle = 1;
				// held straight down the runway by the rudder and wings level by the stick, unless the test's turning it
				const float aside = p.X - 0, heading = std::atan2(nose.X, nose.Z);
				d.rudder = clamp1(-heading * 4 - aside * 0.05f);
				d.right = clamp1(-r->bank * 2.5f);
				// the nose held where it's to be: pulled toward `aim` radians
				const auto hold = [&](float aim) { d.forward = clamp1((r->pitch - aim) * 6); };
				switch (r->doing) {
				case Doing::Rolling:
					d.forward = -0.3f; // a little back stick, the weight kept off the nose wheel
					if (pace > t.rotate)
						hold(8 * PI_F / 180);
					if (height > 3) {
						r->lifted_at = p.Z - 0;
						r->lifted_after = r->clock;
						r->doing = Doing::Climbing;
						r->since = 0;
					}
					break;
				case Doing::Climbing:
					hold(7 * PI_F / 180);
					if (r->since > 8) {
						r->doing = Doing::RollingRight;
						r->since = 0;
					}
					break;
				case Doing::RollingRight:
				case Doing::RollingLeft: {
					const int side = r->doing == Doing::RollingRight ? 0 : 1;
					hold(5 * PI_F / 180);
					d.right = side == 0 ? 1 : -1;
					d.rudder = 0; // the turn it rolls into is let happen: the rudder held against it rolls it back
					r->banked[side] = side == 0 ? std::max(r->banked[side], r->bank) : std::min(r->banked[side], r->bank);
					if (r->since > 1.2f) {
						r->doing = side == 0 ? Doing::Levelling : Doing::Steadying;
						r->since = 0;
					}
					break;
				}
				case Doing::Levelling:
					hold(5 * PI_F / 180);
					if (r->since > 5) {
						r->doing = Doing::RollingLeft;
						r->since = 0;
					}
					break;
				case Doing::Steadying: // wings levelled again before it's pulled
					hold(5 * PI_F / 180);
					if (r->since > 5) {
						r->doing = Doing::Pitching;
						r->since = 0;
						r->pitched = r->pitched_from = r->pitch;
					}
					break;
				case Doing::Pitching:
					d.forward = -t.pull;
					r->pitched = std::max(r->pitched, r->pitch);
					if (r->since > 1) {
						r->doing = Doing::Stalling;
						r->since = 0;
					}
					break;
				case Doing::Stalling: {
					// the throttle closed and the nose held up until it's slowed to just above flying (a
					// jet's going too fast to stall by hauling back: it loops); then the stick held back
					// until it lets go; then the nose let down and power on, as it's flown out of one
					const float held = r->stalled_at < 0 ? 0 : r->since - r->stalled_at;
					d.throttle = r->stalled_at < 0 || held < 7 ? 0 : 1;
					if (r->stalled_at < 0) {
						hold(8 * PI_F / 180);
						if (pace < t.rotate * 1.15f) {
							r->stalled_at = r->since;
							r->stall_from = height;
						}
					} else if (held < 7) {
						d.forward = -1;
					} else {
						hold(-3 * PI_F / 180);
					}
					if (r->stalled_at >= 0)
						r->stall_lost = std::max(r->stall_lost, r->stall_from - height);
					if (held > 7 && r->pitch > -0.35f && w.motion().velocity(r->id).value_or(v3f(0)).Y / BS > -3)
						r->recovered = true;
					if (held > 19 || r->since > 40)
						r->doing = Doing::Done;
					break;
				}
				default:
					break;
				}
				w.motion().drive(*e, 1, d);
			});

			c.after(4, [&c, check, r, plane, &w, &t] {
				EntitySAO *e = plane();
				check(e, "it's there");
				if (!e)
					return c.finish();
				const std::optional<float> mass = w.motion().mass(r->id);
				piece::Machine m(c.server());
				m.read(e->accessObjectProperties()->piece);
				workshop::Materials none;
				const physics::Assembly a = workshop::compile(m, none, c.server());
				const physics::Balance b = physics::balanceOf(a);
				c.say(format("AIRCRAFT note %.0f kg, %zu bodies, %zu hinges (%zu controls), %zu wheels, %zu propellers, %zu jets",
						mass.value_or(0), a.bodies.size(), a.hinges.size(),
						(size_t)std::count_if(a.hinges.begin(), a.hinges.end(), [](const physics::Hinge &h) { return h.control.has_value(); }),
						a.wheels.size(), a.propellers.size(), a.jets.size()));
				c.say(format("AIRCRAFT note its mass at %.2f, its lift at %.2f along it (m)", b.mass_at.Z, b.lift_at.Z));
				if (t.by == Pushed::Propeller)
					check(a.propellers.size() == 1 && a.propellers[0].radius > 0.7f, format("it has a propeller (%.2f m across)", a.propellers.empty() ? 0 : a.propellers[0].radius * 2));
				else
					check(a.jets.size() == 1 && a.propellers.empty(), format("it has a jet (%.0f kN)", a.jets.empty() ? 0 : a.jets[0].thrust / 1000));
				check(a.wheels.size() == 3, format("it stands on three wheels (%zu)", a.wheels.size()));
				check(b.lifts && b.mass_at.Z > b.lift_at.Z + 0.1f, format("its mass is ahead of its lift (%.2f m)", b.mass_at.Z - b.lift_at.Z));
				check(w.motion().seat(r->id).has_value(), "it has a seat");
				const float speed = w.motion().velocity(r->id).value_or(v3f(99)).getLength() / BS;
				check(speed < 0.1f, format("it settles (%.2f m/s)", speed));
				check(std::fabs(r->bank) < 0.05f && std::fabs(r->pitch) < 0.12f, format("it stands level (banked %.3f, pitched %.3f)", r->bank, r->pitch));
				// sat in with the throttle closed, and left a while as a pilot does: it goes to sleep
				w.motion().drive(*e, 1, physics::Drive{});
			});
			c.after(4 + SITS, [r] { r->doing = Doing::Rolling; });
			// judged once it's flown it all, or when it's had long enough (a server slower than the clock)
			c.after(4 + SITS + t.flown, [r, judge] {
				if (!r->judged)
					judge();
			});
		});
	});
}

void aircraft(Context &c)
{
	fly(c, MONOPLANE);
}

void jet(Context &c)
{
	fly(c, SABRE);
}

} // namespace probe
