// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/game/walked.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/game/interact/doors.h"
#include "src/engine/runtime/sim/machines/workshop/footing.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <numbers>

namespace game_test {

using namespace navigate;

namespace {
constexpr float RADIUS = 0.3f, HEIGHT = 1.75f, EYE = 1.6f; // a player's, on its client
constexpr float TURN = 6.2832f;                            // rad/s, as a body's view turns
constexpr int RAYS = 300;
}

Walked::Walked(Opts o) : m_w(o.world), m_opts(o)
{
	Map &map = m_w.env->getMap();
	const NodeDefManager *ndef = m_w.nodes.get();
	physics::World::Opts p{};
	p.field = [](const v3d &, const v3f &) { return physics::Here{ v3f(0, -9.81f, 0), 1.2f }; };
	p.read = [&map, ndef](v3s16 block) -> std::optional<physics::World::Opts::GroundRead> {
		std::optional<workshop::GroundSnapshot> snap = workshop::GroundSnapshot::take(map, block);
		if (!snap)
			return std::nullopt;
		return [snap = std::move(*snap), ndef, atlas = map.getAtlas()] { return snap.parts(ndef, atlas, workshop::Seam::Open); };
	};
	m_physics = std::make_unique<physics::World>(p);
	const auto solid = [&map, ndef](v3s16 n) {
		if (const std::optional<shape::Shape> s = map.solidShape(n))
			return s->half();
		return ndef->get(map.getNode(n)).walkable;
	};
	movement::Mover::Opts m{ *m_physics, solid, solid,
		[](const v3d &, v3f) { return physics::Here{ v3f(0, -9.81f, 0), 1.2f }; },
		[](const v3d &, const v3d &, v3f velocity) { return velocity; }, nullptr,
		[](const std::string &what) { if (std::getenv("WAY_TRACE")) std::fprintf(stderr, "say %s\n", what.c_str()); },
		[&map, ndef](const v3d &at) { return ndef->get(map.getNode(nodeOf(v3f::from(at)))).climbable; } };
	m_mover = std::make_unique<movement::Mover>(std::move(m), RADIUS, HEIGHT, v3d::from(o.foot));
}

void Walked::put(v3f foot)
{
	m_mover->onItsFeet();
	m_mover->place(v3d::from(foot), v3f());
}

void Walked::settle()
{
	for (int step = 0; step < 300; step++) {
		const v3f was = foot();
		m_mover->step({});
		if (step > 30 && (foot() - was).getLength() < 1e-3f && m_physics->character(m_mover->id()).on_ground)
			return;
	}
}

void Walked::changed(v3s16 node)
{
	for (int x = -1; x <= 1; x++)
		for (int y = -1; y <= 1; y++)
			for (int z = -1; z <= 1; z++)
				m_there.erase(chunkOf(node + v3s16(x, y, z)));
	m_physics->groundChanged(chunkOf(node));
}

const Chunk *Walked::there(v3s16 block)
{
	auto it = m_there.find(block);
	if (it == m_there.end()) {
		Map &map = m_w.env->getMap();
		const std::optional<workshop::Footing> f = workshop::Footing::take(map, block);
		it = m_there.emplace(block, f ? std::make_shared<const Chunk>(f->cells(*m_w.nodes, map.getAtlas())) : nullptr).first;
		if (it->second && m_opts.knows == Knows::Loaded)
			m_memory.set(block, it->second);
	}
	return it->second.get();
}

plan::Route Walked::known(const Goal &goal)
{
	Memory all;
	const v3s16 middle = chunkOf(nodeOf(foot()));
	for (int x = -Window::REACH; x <= Window::REACH; x++)
		for (int y = -4; y <= 4; y++)
			for (int z = -Window::REACH; z <= Window::REACH; z++)
				if (const v3s16 b = middle + v3s16(x, y, z); there(b))
					all.set(b, m_there.at(b));
	return plan::route(all.window(nodeOf(foot())), { .from = foot(), .goal = goal, .able = m_opts.able, .most = 400000 });
}

std::string Walked::drawn(v3s16 node)
{
	std::string out;
	for (int y = 4; y >= -4; y--) {
		for (int z = -6; z <= 6; z++) {
			const v3s16 p = node + v3s16(0, y, z);
			const Chunk *c = there(chunkOf(p));
			const Cell cell = c ? c->cells[indexIn(p)] : Cell{};
			char said[40];
			std::snprintf(said, sizeof(said), "%2d<%2d-%2d>%2d%c ", cell.sides[2], cell.from, cell.top, cell.sides[3],
					cell.has(Cell::WATER) ? '~' : cell.has(Cell::CLIMB) ? 'H' : cell.has(Cell::DOOR) ? 'D' : cell.has(Cell::HARM) ? '!' : ' ');
			out += said;
		}
		out += "\n";
	}
	return out;
}

Walked::Went Walked::go(const Goal &goal, float seconds, const std::function<void(float)> &each)
{
	const Sight::There asked = [this](v3s16 b) { return there(b); };
	Journey journey({ .goal = goal, .able = m_opts.able });
	Went went;
	bool pressed = false, crouched = false;
	std::optional<float> headed; // the way it was going
	float left_at = foot().Y;    // how high it last stood
	static const bool tracing = std::getenv("WAY_TRACE") != nullptr;
	if (m_opts.knows == Knows::Loaded) { // all of it, as a body told everything has
		const v3s16 middle = chunkOf(nodeOf(foot()));
		for (int x = -4; x <= 4; x++)
			for (int y = -3; y <= 3; y++)
				for (int z = -4; z <= 4; z++)
					there(middle + v3s16(x, y, z));
	}
	for (int step = 0; went.took < seconds; went.took += (float)physics::STEP, step++) {
		if (each)
			each(went.took);
		const physics::World::CharacterState c = m_physics->character(m_mover->id());
		const v3f at = foot();
		const State now{ .foot = at, .velocity = c.velocity, .ground = c.on_ground,
			.climbing = m_w.nodes->get(m_w.env->getMap().getNode(nodeOf(at + v3f(0, 0.5f, 0)))).climbable, .busy = m_mover->busy(), .yaw = m_yaw };
		// (a river's is a fill in the open part of its nodes, not a node of water: as the plan has it)
		if (const Cell *chest = cell(nodeOf(at + v3f(0, 1, 0))); chest && chest->has(Cell::WATER)) {
			went.wet = true;
			return went;
		}
		Sight::feel(at, 1, asked, m_memory);
		m_sight.look({ .at = at + v3f(0, EYE, 0), .yaw = m_yaw, .pitch = m_pitch }, RAYS, asked, m_memory);
		const Journey::Told told = journey.step(now, (float)physics::STEP);
		if (told.ask) {
			const auto from = std::chrono::steady_clock::now();
			const plan::Route route = plan::route(m_memory.window(nodeOf(at)), *told.ask);
			journey.planned(route);
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
			went.planning += ms;
			went.worst = std::max(went.worst, ms);
			went.replans++;
			if (tracing) {
				if (!told.ask->shut.empty()) // the last way it gave up on
					std::fprintf(stderr, "%.2f shut %d, last %d,%d,%d to %d,%d,%d\n", went.took, (int)told.ask->shut.size(), told.ask->shut.back().from.X,
							told.ask->shut.back().from.Y, told.ask->shut.back().from.Z, told.ask->shut.back().to.X, told.ask->shut.back().to.Y, told.ask->shut.back().to.Z);
				std::fprintf(stderr, "%.2f plan end %d cost %.1f left %.1f to %.1f,%.1f,%.1f:", went.took, (int)route.end, route.cost, route.left,
						told.ask->goal.at.X, told.ask->goal.at.Y, told.ask->goal.at.Z);
				for (size_t i = 0; i < route.steps.size() && i < 8; i++)
					std::fprintf(stderr, " %d(%d,%d+%d,%d)%s", (int)route.steps[i].how, route.steps[i].at.node.X, route.steps[i].at.node.Y,
							route.steps[i].at.up, route.steps[i].at.node.Z, route.steps[i].guessed ? "?" : "");
				std::fprintf(stderr, "\n");
				if (route.steps.size() > 1 && route.steps[1].guessed)
					for (int y = 2; y >= -3; y--) {
						const v3s16 p = route.steps[1].at.node + v3s16(0, y, 0);
						const Cell a = m_memory.at(p), b = *cell(p);
						std::fprintf(stderr, "   unseen %d,%d,%d: %d top %d is %d; there top %d is %d\n", p.X, p.Y, p.Z, a.known(), a.top, a.is, b.top, b.is),
								std::fprintf(stderr, "          from %d sides %d %d %d %d\n", b.from, b.sides[0], b.sides[1], b.sides[2], b.sides[3]);
					}
			}
		}
		if (told.end) {
			went.why = told.end;
			return went;
		}
		const float turn = std::remainder(told.keys.yaw - m_yaw, 2 * std::numbers::pi_v<float>);
		m_yaw += std::clamp(turn, -TURN * (float)physics::STEP, TURN * (float)physics::STEP);
		m_pitch += std::clamp(told.keys.pitch - m_pitch, -TURN * (float)physics::STEP, TURN * (float)physics::STEP);
		if (told.keys.use) {
			interact::doors::use(*m_w.env, *m_w.nodes, *told.keys.use, at + v3f(0, EYE, 0));
			changed(*told.keys.use);
		}
		if (told.keys.jump && !pressed)
			m_mover->pressJump();
		pressed = told.keys.jump;
		if (told.keys.crouch && !crouched)
			m_mover->pressCrouch();
		crouched = told.keys.crouch;
		movement::Mover::Input in;
		// (turned well off its way, it turns before it goes)
		in.ahead = std::fabs(turn) > 0.9f ? 0 : told.keys.ahead ? 1 : told.keys.back ? -1 : 0;
		in.run = told.keys.run && in.ahead > 0 ? movement::RUN : 1;
		in.yaw = m_yaw;
		in.jump = told.keys.jump;
		in.asked = told.keys.crouch ? figure::Stance::CROUCH : figure::Stance::STAND;
		if (tracing && step % 6 == 0)
			std::fprintf(stderr, "%.2f at %.2f,%.2f,%.2f v %.1f,%.1f,%.1f %s%s ahead %.0f jump %d yaw %.2f\n", went.took, at.X, at.Y, at.Z,
					c.velocity.X, c.velocity.Y, c.velocity.Z, now.ground ? "ground" : "air", now.busy ? " busy" : "", in.ahead, in.jump, m_yaw);
		went.hung |= m_mover->stance() == figure::Stance::HANG;
		const movement::Mover::Stepped stepped = m_mover->step(in);
		const v3f gone = foot() - at;
		went.went += std::hypot(gone.X, gone.Z);
		if (std::hypot(gone.X, gone.Z) > 1 * (float)physics::STEP) {
			const float way = std::atan2(-gone.X, gone.Z);
			if (headed)
				went.turned += std::fabs(std::remainder(way - *headed, 2 * std::numbers::pi_v<float>));
			headed = way;
		}
		if (stepped.on_ground) {
			went.fell += left_at - foot().Y > 1.5f;
			left_at = foot().Y;
		}
		if (stepped.landed)
			went.hardest = std::max(went.hardest, -stepped.fell_at.Y);
	}
	return went;
}

} // namespace game_test
