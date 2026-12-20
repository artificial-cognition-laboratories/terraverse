// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include "src/engine/runtime/sim/machines/workshop/across.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/runtime/sim/machines/workshop/ground_read.h"
#include "src/engine/runtime/sim/machines/workshop/entities.h"
#include "src/engine/runtime/sim/machines/workshop/fracture.h"
#include "src/engine/runtime/sim/machines/workshop/rubble.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/system/log.h"
#include <random>
#include <chrono>

#include "src/engine/platform/base/gamedef.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/objects/object_properties.h"
#include "src/engine/runtime/sim/machines/piece/frame.h"
#include "src/engine/runtime/sim/machines/piece/machine.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/util/math/numeric.h"
#include "src/engine/platform/util/data/serialize.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace workshop {

namespace {

// A player as the physics pushes with them (nodes): a little wider than
// they collide, so what they walk into is pushed before they're stopped.
constexpr float PLAYER_RADIUS = 0.35f, PLAYER_HEIGHT = 1.8f;

// An entity's turn as a rotation matrix: R[r][c] is m[c * 4 + r].
core::matrix4 turnOf(v3f rotation)
{
	core::matrix4 m = piece::frame(v3f(0), rotation);
	return m;
}


} // namespace

v3f turned(const physics::Quat &q, v3f v)
{
	const v3f u(q.x, q.y, q.z);
	return u * (2 * u.dotProduct(v)) + v * (q.w * q.w - u.dotProduct(u)) + u.crossProduct(v) * (2 * q.w);
}

physics::Quat quatOf(v3f rotation)
{
	const core::matrix4 m = turnOf(rotation);
	auto R = [&](int r, int c) { return m[c * 4 + r]; };
	// the usual matrix to quaternion, by its largest diagonal
	physics::Quat q;
	const float t = R(0, 0) + R(1, 1) + R(2, 2);
	if (t > 0) {
		const float s = std::sqrt(t + 1) * 2;
		q = { (R(2, 1) - R(1, 2)) / s, (R(0, 2) - R(2, 0)) / s, (R(1, 0) - R(0, 1)) / s, s / 4 };
	} else if (R(0, 0) > R(1, 1) && R(0, 0) > R(2, 2)) {
		const float s = std::sqrt(1 + R(0, 0) - R(1, 1) - R(2, 2)) * 2;
		q = { s / 4, (R(0, 1) + R(1, 0)) / s, (R(0, 2) + R(2, 0)) / s, (R(2, 1) - R(1, 2)) / s };
	} else if (R(1, 1) > R(2, 2)) {
		const float s = std::sqrt(1 + R(1, 1) - R(0, 0) - R(2, 2)) * 2;
		q = { (R(0, 1) + R(1, 0)) / s, s / 4, (R(1, 2) + R(2, 1)) / s, (R(0, 2) - R(2, 0)) / s };
	} else {
		const float s = std::sqrt(1 + R(2, 2) - R(0, 0) - R(1, 1)) * 2;
		q = { (R(0, 2) + R(2, 0)) / s, (R(1, 2) + R(2, 1)) / s, s / 4, (R(1, 0) - R(0, 1)) / s };
	}
	return q;
}

v3f rotationOf(const physics::Quat &q)
{
	const float x = q.x, y = q.y, z = q.z, w = q.w;
	core::matrix4 m;
	auto set = [&](int r, int c, float v) { m[c * 4 + r] = v; };
	set(0, 0, 1 - 2 * (y * y + z * z));
	set(0, 1, 2 * (x * y - z * w));
	set(0, 2, 2 * (x * z + y * w));
	set(1, 0, 2 * (x * y + z * w));
	set(1, 1, 1 - 2 * (x * x + z * z));
	set(1, 2, 2 * (y * z - x * w));
	set(2, 0, 2 * (x * z - y * w));
	set(2, 1, 2 * (y * z + x * w));
	set(2, 2, 1 - 2 * (x * x + y * y));
	// piece::frame sets the matrix from the rotation negated
	const v3f r = -getPitchYawRoll(m);
	return v3f(wrapDegrees_0_360(r.X), wrapDegrees_0_360(r.Y), wrapDegrees_0_360(r.Z));
}

const RoleKind ROLES[size_t(Role::Count)] = { { "none" }, { "seat" }, { "motor" } };

void Materials::set(content_t c, const Material &m)
{
	if (!(m.density > 0) || !std::isfinite(m.density) || !(m.friction >= 0) || !std::isfinite(m.friction))
		throw std::invalid_argument("a material's density is more than 0 and its friction 0 or more");
	if (m.role >= Role::Count)
		throw std::invalid_argument("a material's role is one of none, seat, motor");
	if (!(m.power >= 0) || !std::isfinite(m.power) || (m.power > 0) != (m.role == Role::Motor))
		throw std::invalid_argument("a motor has a power (W, more than 0), and nothing else does");
	if (!(m.rpm >= 0) || !std::isfinite(m.rpm) || (m.rpm >= 1000) != (m.role == Role::Motor))
		throw std::invalid_argument("a motor turns at most some rpm (1000 or more), and nothing else does");
	if (m_by_content.size() <= c)
		m_by_content.resize(c + 1);
	m_by_content[c] = m;
}

const Material *Materials::get(content_t c) const
{
	return c < m_by_content.size() && m_by_content[c] ? &*m_by_content[c] : nullptr;
}

std::vector<std::pair<content_t, Material>> Materials::all() const
{
	std::vector<std::pair<content_t, Material>> out;
	for (size_t c = 0; c < m_by_content.size(); c++)
		if (m_by_content[c])
			out.push_back({ (content_t)c, *m_by_content[c] });
	return out;
}

physics::Field fieldOf(const orbit::Field &field)
{
	return [&field](const v3d &at, const v3f &velocity) {
		if (const std::optional<orbit::Field::Here> h = field.at(at, velocity))
			return physics::Here{ h->gravity, h->air };
		// outside every grid (a seam between tiles, for a moment): straight
		// down at the surface's pull, no air
		return physics::Here{ v3f(0, -SURFACE_G, 0), 0 };
	};
}

Motion::Motion(ServerEnvironment &env, IGameDef *gamedef, const Materials &materials, const orbit::Field &field,
		const std::optional<planet::Atlas> &atlas) :
	m_env(env), m_atlas(atlas), m_gamedef(gamedef), m_materials(materials)
{
	m_world = std::make_unique<physics::World>(physics::World::Opts{ fieldOf(field),
			[this](v3s16 block) { return ground(block); },
			[this](const v3d &at) { return surfaceGrip(m_env.getMap(), m_gamedef->ndef(), m_materials, at); } });
}

Motion::~Motion() = default;

v3s16 facing2(u8 param2)
{
	// as core.dir_to_facedir: 0 is +z, then clockwise from above
	static const v3s16 DIRS[4] = { { 0, 0, 1 }, { 1, 0, 0 }, { 0, 0, -1 }, { -1, 0, 0 } };
	return DIRS[param2 & 3];
}

v3s32 fittingCorner(v3s32 at, v3s16 normal)
{
	v3s32 c(at.X >> 4 << 4, at.Y >> 4 << 4, at.Z >> 4 << 4);
	for (int a = 0; a < 3; a++)
		if (normal[a] != 0)
			c[a] = normal[a] > 0 ? at[a] + 1 : at[a] - 16;
	return c;
}

u8 facedirOf(v3f look)
{
	if (std::abs(look.X) > std::abs(look.Z))
		return look.X > 0 ? 1 : 3;
	return look.Z >= 0 ? 0 : 2;
}

float surfaceGrip(Map &map, const NodeDefManager *, const Materials &materials, const v3d &at)
{
	const MapNode n = map.getNode(v3s16(std::floor(at.X + 0.5), std::floor(at.Y + 0.5), std::floor(at.Z + 0.5)));
	const Material *m = materials.get(n.getContent());
	return m ? m->friction / physics::Wheel::GRIP : 1;
}

std::optional<physics::GroundParts> groundParts(Map &map, const NodeDefManager *ndef, v3s16 block)
{
	const std::optional<GroundSnapshot> snap = GroundSnapshot::take(map, block);
	if (!snap)
		return std::nullopt;
	// open: a machine reaches it and is carried across (workshop/across.h, sprint 143: a wall, it stopped
	// a plane dead in mid-air at every tile's edge)
	return snap->parts(ndef, map.getAtlas(), Seam::Open);
}

std::optional<physics::GroundParts> Motion::ground(v3s16 block)
{
	return groundParts(m_env.getMap(), m_gamedef->ndef(), block);
}

Motion::Tracked *Motion::tracked(u16 object)
{
	auto it = m_tracked.find(object);
	return it == m_tracked.end() ? nullptr : &it->second;
}

std::vector<Motion::WheelOn> Motion::wheelsOn() const
{
	std::vector<WheelOn> out;
	for (const auto &[object, t] : m_tracked)
		for (const physics::World::Contact &c : m_world->contacts(t.id))
			out.push_back({ object, c });
	return out;
}

void Motion::step(float dtime)
{
	std::vector<ServerActiveObject *> objs;
	m_env.getObjectsInArea(objs, aabb3f(v3f(-1e9f), v3f(1e9f)), [](ServerActiveObject *o) {
		auto *e = dynamic_cast<EntitySAO *>(o);
		return e && !o->isGone() && e->accessObjectProperties()->visual == OBJECTVISUAL_PIECE
				&& !e->accessObjectProperties()->piece.empty();
	});
	std::map<u16, EntitySAO *> seen;
	for (ServerActiveObject *o : objs) {
		auto *e = static_cast<EntitySAO *>(o);
		const std::string &text = e->accessObjectProperties()->piece;
		const size_t hash = std::hash<std::string>{}(text);
		const u16 id = o->getId();
		auto broken = m_broken.find(id);
		if (broken != m_broken.end() && broken->second == hash)
			continue;
		Tracked *t = tracked(id);
		if (t && t->text == hash) {
			seen[id] = e;
			continue;
		}
		try {
			piece::Machine m(m_gamedef);
			m.read(text);
			const physics::Assembly a = compile(m, m_materials, m_gamedef);
			if (t) {
				m_world->rebuild(t->id, a);
				t->text = hash;
				t->seat = a.seat;
			} else {
				const physics::Pose at{ v3d::from(e->getBasePosition() / BS), quatOf(e->getRotation()) };
				m_tracked[id] = { m_world->add(a, at, e->getVelocity() / BS), hash, a.seat, "" };
				if (auto d = m_driven.find(id); d != m_driven.end())
					m_world->drive(m_tracked[id].id, d->second.drive);
				if (m_held.count(id))
					m_world->hold(m_tracked[id].id, true);
				if (auto c = m_carried.find(id); c != m_carried.end())
					m_world->carry(m_tracked[id].id, c->second);
				if (auto g = m_grabbed.find(id); g != m_grabbed.end())
					for (const auto &[who, grab] : g->second)
						grip(id, who, grab, true);
				if (auto p = m_pinned.find(id); p != m_pinned.end())
					m_world->pin(m_tracked[id].id, p->second);
				e->setDriven(true);
			}
			m_broken.erase(id);
			seen[id] = e;
		} catch (const std::exception &ex) {
			errorstream << "physics: machine object " << id << " can't move: " << ex.what() << std::endl;
			m_broken[id] = hash;
			if (t) {
				m_world->remove(t->id);
				m_tracked.erase(id);
			}
			e->setDriven(false);
		}
	}
	for (auto it = m_tracked.begin(); it != m_tracked.end();) {
		if (!seen.count(it->first)) {
			m_world->remove(it->second.id);
			it = m_tracked.erase(it);
		} else {
			++it;
		}
	}
	for (auto it = m_broken.begin(); it != m_broken.end();)
		it = m_env.getActiveObject(it->first) ? std::next(it) : m_broken.erase(it);
	for (auto it = m_held.begin(); it != m_held.end();)
		it = m_env.getActiveObject(*it) ? std::next(it) : m_held.erase(it);
	for (auto it = m_carried.begin(); it != m_carried.end();)
		it = m_env.getActiveObject(it->first) ? std::next(it) : m_carried.erase(it);
	// what's gone isn't driven, and who's gone drives nothing
	for (auto it = m_driven.begin(); it != m_driven.end();) {
		if (m_env.getActiveObject(it->first) && m_env.getActiveObject(it->second.who)) {
			++it;
			continue;
		}
		if (Tracked *t = tracked(it->first))
			m_world->drive(t->id, std::nullopt);
		if (auto *sao = dynamic_cast<PlayerSAO *>(m_env.getActiveObject(it->second.who)))
			sao->setDriving(std::nullopt);
		it = m_driven.erase(it);
	}
	// what's gone isn't hinged
	for (auto it = m_pinned.begin(); it != m_pinned.end();)
		it = m_env.getActiveObject(it->first) ? std::next(it) : m_pinned.erase(it);
	// what's gone isn't grabbed, and who's gone grabs nothing
	for (auto it = m_grabbed.begin(); it != m_grabbed.end();) {
		for (auto g = it->second.begin(); g != it->second.end();) {
			if (m_env.getActiveObject(g->first)) {
				++g;
				continue;
			}
			if (Tracked *t = tracked(it->first))
				m_world->release(t->id, g->first);
			g = it->second.erase(g);
		}
		it = m_env.getActiveObject(it->first) && !it->second.empty() ? std::next(it) : m_grabbed.erase(it);
	}

	// by name: the same order every step, whoever joined when
	std::vector<std::pair<std::string, physics::Capsule>> named;
	for (RemotePlayer *p : m_env.getPlayers())
		if (PlayerSAO *sao = p->getPlayerSAO(); sao && !sao->driving()) // a driver's in their seat, not in the way
			named.push_back({ p->getName(), { v3d::from(sao->getBasePosition() / BS), PLAYER_RADIUS, PLAYER_HEIGHT } });
	std::sort(named.begin(), named.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	std::vector<physics::Capsule> players;
	for (const auto &[n, c] : named)
		players.push_back(c);
	m_world->players(players);

	m_world->step(dtime);

	const planet::Atlas *atlas = m_atlas ? &*m_atlas : nullptr;
	for (auto &[id, t] : m_tracked) {
		EntitySAO *e = seen.at(id);
		// off its grid's edge since it was drawn: into the next, as one (across.h)
		if (atlas)
			if (const std::optional<double> turn = across(*atlas, *m_world, t.id, v3d::from(e->getBasePosition() / BS)))
				actionstream << "workshop: object " << id << " carried over a seam, turned " << *turn * 180 / M_PI << "°" << std::endl;
		const physics::Pose p = m_world->pose(t.id);
		e->setBasePosition(v3f::from(p.position * BS));
		e->setRotation(rotationOf(p.rotation));
		e->setVelocity(m_world->velocity(t.id) * BS);
		std::ostringstream os(std::ios::binary);
		const std::vector<physics::Relative> rel = m_world->relatives(t.id);
		writeU16(os, rel.size());
		for (const physics::Relative &r : rel) {
			writeV3F32(os, r.offset * BS);
			writeF32(os, r.rotation.x);
			writeF32(os, r.rotation.y);
			writeF32(os, r.rotation.z);
			writeF32(os, r.rotation.w);
		}
		if (!rel.empty() && os.str() != t.parts_sent) {
			t.parts_sent = os.str();
			e->sendParts(t.parts_sent);
			t.parts_kept = false;
		} else if (!rel.empty() && !t.parts_kept) {
			// come to rest: said once more, surely (lost, its wheels stayed off it till it next moved)
			e->sendParts(t.parts_sent, true);
			t.parts_kept = true;
		}
	}
	settle(seen);
	fall();
}

Motion::Crater Motion::blast(v3f centre, float power)
{
	// Objects first: each's own cells, or (a machine this doesn't judge) a node's face of it.
	for (auto &[id, t] : m_tracked) {
		if (m_world->held(t.id))
			continue;
		const v3f at = v3f::from(m_world->pose(t.id).position);
		if ((at - centre).getLength() > BLAST_REACH * 2)
			continue;
		ServerActiveObject *o = m_env.getActiveObject(id);
		auto *e = dynamic_cast<EntitySAO *>(o);
		if (!e)
			continue;
		try {
			piece::Machine m(m_gamedef);
			const std::string &text = e->accessObjectProperties()->piece;
			m.read(text);
			if (std::optional<Blasted> b = blasted(m, m_materials, m_gamedef, *m_world, t.id, centre, power)) {
				m_world->impulse(t.id, b->impulse, v3d::from(centre));
				if (!m_driven.count(id)) {
					// (ahead of what's waiting: this is the news)
					m_to_judge.erase(std::remove_if(m_to_judge.begin(), m_to_judge.end(), [&](const Judging &j) { return j.object == id; }), m_to_judge.end());
					m_to_judge.insert(m_to_judge.begin(), Judging{ id, std::hash<std::string>{}(text), true,
							std::make_shared<StructureQuestion>(std::move(b->question)) });
				}
			} else {
				const v3f away = at - centre;
				const float r2 = std::max(away.getLengthSQ(), 1.f);
				m_world->impulse(t.id, v3f(away).normalize() * (power / r2), v3d::from(centre));
			}
		} catch (const std::exception &ex) {
			errorstream << "physics: blast on object " << id << ": " << ex.what() << std::endl;
		}
	}
	// Then the ground: each block gone as far out as the blast overcomes what it takes.
	Map &map = m_env.getMap();
	const NodeDefManager *ndef = m_gamedef->ndef();
	// How far it digs goes as the cube root of its power over the ground's strength, as real
	// craters do: this is what makes it about 3.6 nodes in dirt for 1500.
	constexpr float CRATERING = 930;
	constexpr float BRITTLE = 1e3;  // J/m²: tougher than this (wood, metal) isn't cracked through already
	constexpr float ROCK_MASS = 10; // a rock mass's strength under its flawless crystal's (Hoek–Brown, fair rock)
	std::map<content_t, u32> dug; // sixteenths of it, by what they were
	float furthest = 0;
	const auto reachIn = [&](const MapNode &n) -> float {
		const ContentFeatures &f = ndef->get(n);
		if (f.liquid_type != LIQUID_NONE || itemgroup_get(f.groups, "liquid")) // (the matter's to move, not this)
			return 0;
		if (!f.walkable) // plants and such: nothing to them
			return std::cbrt(CRATERING * power / 1e5f);
		const Material *mat = m_materials.get(n.getContent());
		if (!mat || mat->tension <= 0)
			return 0;
		// a brittle block in bulk is cracked rock, a tenth as strong as its flawless crystal (sprint 154: granite's
		// 5e7 left a charge's blast nothing to cut); past 3e4 it's the ground's weight holding it in, not what
		// binds it: sand digs as soil does
		const float bulk = mat->toughness < BRITTLE ? mat->tension / ROCK_MASS : mat->tension;
		return std::cbrt(CRATERING * power / std::max(bulk, 3e4f));
	};
	constexpr int MOST_REACH = 12;
	const v3s16 middle = floatToInt(centre, 1.f);
	for (s16 y = -MOST_REACH; y <= MOST_REACH; y++)
		for (s16 z = -MOST_REACH; z <= MOST_REACH; z++)
			for (s16 x = -MOST_REACH; x <= MOST_REACH; x++) {
				const v3s16 p = middle + v3s16(x, y, z);
				const MapNode n = map.getNode(p);
				if (n.getContent() == CONTENT_AIR || n.getContent() == CONTENT_IGNORE)
					continue;
				const float r = std::min(reachIn(n), (float)MOST_REACH);
				if (r <= 0)
					continue;
				const v3f off = v3f::from(p) - centre;
				const float half = 0.87f; // a corner's distance from a node's middle
				if (off.getLength() - half > r)
					continue;
				const bool solid = ndef->get(n).walkable;
				const shape::Shape *had = map.getShape(p);
				shape::Shape s = had ? *had : shape::Shape::whole();
				const shape::Shape before = s;
				const u32 was = solid ? (u32)s.count() : 0;
				if (off.getLength() + half <= r) {
					if (solid)
						dug[n.getContent()] += was;
					furthest = std::max(furthest, r);
					m_env.removeNode(p);
					continue;
				}
				for (s16 cy = 0; cy < shape::STEPS; cy++)
					for (s16 cz = 0; cz < shape::STEPS; cz++)
						for (s16 cx = 0; cx < shape::STEPS; cx++) {
							const v3f c = off + (v3f(cx, cy, cz) + v3f(0.5f)) / (float)shape::STEPS - v3f(0.5f);
							if (s.has(v3s16(cx, cy, cz)) && c.getLength() <= r)
								s.set(v3s16(cx, cy, cz), false);
						}
				if (s == before)
					continue;
				if (solid) // (a plant's nothing to speak of: it isn't ground to throw or lay)
					dug[n.getContent()] += was - (u32)s.count();
				furthest = std::max(furthest, r);
				if (s.empty())
					m_env.removeNode(p);
				else
					map.setShape(p, s);
			}
	Crater crater;
	u32 most = 0, total = 0;
	for (const auto &[c, n] : dug) {
		total += n;
		if (n > most) {
			most = n;
			crater.material = c;
		}
	}
	if (!total)
		return crater;
	crater.radius = furthest;

	// The throw: chunks of what was dug, a quarter to half a node, out and up.
	std::mt19937 random((u32)(centre.X * 16) * 73856093u ^ (u32)(centre.Y * 16) * 19349663u ^ (u32)(centre.Z * 16) * 83492791u);
	const auto between = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(random); };
	constexpr int MOST_CHUNKS = 16;
	constexpr float CHUNKS_SHARE = 0.15f, FALLOUT_SHARE = 0.5f; // of what's dug; the rest's packed into the walls
	Entities entities(m_env, m_gamedef);
	std::vector<std::pair<content_t, u32>> by(dug.begin(), dug.end());
	std::discrete_distribution<size_t> pick = [&] {
		std::vector<double> w;
		for (const auto &[c, n] : by)
			w.push_back(n);
		return std::discrete_distribution<size_t>(w.begin(), w.end());
	}();
	u32 thrown = 0;
	const float speed = std::sqrt(power / 1500.f) * 12;
	for (int i = 0; i < MOST_CHUNKS && thrown < total * CHUNKS_SHARE; i++) {
		const content_t c = by[pick(random)].first;
		if (!m_materials.get(c))
			continue;
		const int side = (int)between(4, 9);
		shape::Shape cube = shape::Shape::whole();
		for (s16 y = 0; y < shape::STEPS; y++)
			for (s16 z = 0; z < shape::STEPS; z++)
				for (s16 x = 0; x < shape::STEPS; x++)
					cube.set(v3s16(x, y, z), x < side && y < side && z < side);
		piece::Object o(m_gamedef);
		o.design().map().setNode({ 0, 0, 0 }, MapNode(c));
		o.design().map().setShape({ 0, 0, 0 }, cube);
		o.build();
		piece::Machine m(m_gamedef);
		m.add({ std::move(o), piece::Pose{ v3s32(0), 0 } });
		const float turn = between(0, 6.2832f), rise = between(0.35f, 1.3f);
		const v3f dir = v3f(std::cos(turn) * std::cos(rise), std::sin(rise), std::sin(turn) * std::cos(rise));
		EntitySAO &e = entities.spawn((centre + dir * (furthest * between(0.2f, 0.6f))) * BS, v3f(between(0, 360), between(0, 360), 0), m);
		e.setVelocity(dir * (speed * between(0.5f, 1.3f)) * BS);
		m_rubble.insert(e.getId());
		thrown += side * side * side;
	}

	// The fallout: a rim, thickest at the lip, what wasn't thrown or packed in.
	// sixteenths a column, each way: finer costs more than it shows, on a big rim more
	const int GRAIN = furthest > 5 ? 4 : 2;
	const s32 cx = (s32)std::floor((centre.X + 0.5f) * shape::STEPS), cz = (s32)std::floor((centre.Z + 0.5f) * shape::STEPS);
	const s32 top = (s32)std::floor((centre.Y + 0.5f) * shape::STEPS) + (s32)((furthest + 2) * shape::STEPS);
	const float inner = furthest * shape::STEPS, outer = inner * 1.7f;
	double spread = 0;
	for (s32 z = -(s32)outer; z <= (s32)outer; z += GRAIN)
		for (s32 x = -(s32)outer; x <= (s32)outer; x += GRAIN) {
			const float d = std::sqrt((float)(x * x + z * z));
			if (d >= inner && d <= outer)
				spread += inner * inner * inner / (d * d * d) * GRAIN * GRAIN;
		}
	const double lay = std::max(0.0, total * (double)FALLOUT_SHARE - thrown);
	if (spread > 0 && lay > 0) {
		const float lip = std::min(32.f, (float)(lay / spread));
		Fallout f;
		f.laying = std::make_unique<Laying>(map, ndef, [this](v3s16 p, MapNode n) { m_env.setNode(p, n); });
		f.top = top;
		f.grain = GRAIN;
		f.material = crater.material;
		for (s32 z = -(s32)outer; z <= (s32)outer; z += GRAIN)
			for (s32 x = -(s32)outer; x <= (s32)outer; x += GRAIN) {
				const float d = std::sqrt((float)(x * x + z * z));
				if (d < inner || d > outer)
					continue;
				const float rough = between(0.6f, 1.4f);
				const int height = (int)(lip * inner * inner * inner / (d * d * d) * rough + between(0, 1));
				if (height > 0)
					f.columns.push_back({ cx + x, cz + z, height });
			}
		// in no order: it rains down all round, not swept across
		std::shuffle(f.columns.begin(), f.columns.end(), random);
		m_fallout.push_back(std::move(f));
	}
	return crater;
}

void Motion::fall()
{
	constexpr float BUDGET = 8; // ms a server step: a big rim comes down in a few seconds
	const auto began = std::chrono::steady_clock::now();
	const auto spent = [&] { return std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - began).count(); };
	for (auto it = m_fallout.begin(); it != m_fallout.end() && spent() < BUDGET;) {
		Fallout &f = *it;
		// a block's worth at a time, written as it goes: what's come down is seen coming down
		constexpr size_t BATCH = 128;
		size_t laid = 0;
		for (; f.next < f.columns.size() && laid < BATCH && spent() < BUDGET; f.next++, laid++) {
			const Fallout::Column &c = f.columns[f.next];
			for (int h = 0; h < c.height; h++)
				for (int a = 0; a < f.grain; a++)
					for (int b = 0; b < f.grain; b++)
						f.laying->drop(v3s32(c.x + a, f.top, c.z + b), f.material);
		}
		const bool written = f.laying->finish(std::max(0.f, BUDGET - spent()));
		if (written && f.next >= f.columns.size())
			it = m_fallout.erase(it);
		else
			break;
	}
}

bool Motion::crumble(u16 id, EntitySAO &e, physics::World::Id body)
{
	constexpr size_t MOST_CELLS_CRUMBLED = 256; // 4 nodes' worth: bigger holds together as a lump
	constexpr float WEAKEST = 1e5f;             // Pa: rock's past this, and stays rubble
	piece::Machine m(m_gamedef);
	m.read(e.accessObjectProperties()->piece);
	const std::optional<StructureOf> s = structureOf(m, m_materials, m_gamedef);
	if (!s || s->cells.size() > MOST_CELLS_CRUMBLED)
		return false;
	for (const physics::StructureCell &c : s->structure.cells)
		if (c.tension <= 0 || c.tension > WEAKEST)
			return false;
	const physics::Pose pose = m_world->pose(body);
	const core::matrix4 at = m.parts().front().pose.matrix();
	Laying laying(m_env.getMap(), m_gamedef->ndef(), [&](v3s16 p, MapNode n) { m_env.setNode(p, n); });
	m.parts().front().object.built().each([&](v3s16 n, MapNode node, const shape::Shape *cut) {
		for (s16 y = 0; y < shape::STEPS; y++)
			for (s16 z = 0; z < shape::STEPS; z++)
				for (s16 x = 0; x < shape::STEPS; x++) {
					if (cut && !cut->has(v3s16(x, y, z)))
						continue;
					v3f local = v3f::from(n) * BS + (v3f(x, y, z) + v3f(0.5f)) / (float)shape::STEPS * BS - v3f(BS / 2);
					at.transformVect(local);
					const v3f world = turned(pose.rotation, local / BS) + v3f::from(pose.position);
					laying.drop(v3s32((s32)std::floor((world.X + 0.5f) * shape::STEPS),
							(s32)std::floor((world.Y + 0.5f) * shape::STEPS),
							(s32)std::floor((world.Z + 0.5f) * shape::STEPS)), node.getContent());
				}
	});
	laying.finish();
	e.markForRemoval();
	return true;
}

void Motion::settle(const std::map<u16, EntitySAO *> &seen)
{
	const auto inHands = [&](u16 id) {
		return m_held.count(id) || m_carried.count(id) || m_grabbed.count(id) || m_driven.count(id);
	};
	const auto pending = [&](u16 id) {
		for (const Judging &j : m_to_judge)
			if (j.object == id)
				return true;
		return m_judging && m_judging->object == id;
	};
	const auto ask = [&](u16 id, physics::World::Id body, const std::optional<physics::World::Blow> &blow) {
		try {
			const std::string &text = seen.at(id)->accessObjectProperties()->piece;
			piece::Machine m(m_gamedef);
			m.read(text);
			if (std::optional<StructureQuestion> q = asked(m, m_materials, m_gamedef, *m_world, body, blow))
				m_to_judge.push_back({ id, std::hash<std::string>{}(text), blow.has_value(),
						std::make_shared<StructureQuestion>(std::move(*q)) });
		} catch (const std::exception &ex) {
			errorstream << "physics: can't tell whether object " << id << " holds: " << ex.what() << std::endl;
		}
	};
	for (auto &[id, t] : m_tracked) {
		const bool rest = m_world->asleep(t.id) && m_world->tier(t.id) == physics::Tier::Live;
		const std::optional<physics::World::Blow> blow = m_world->blow(t.id);
		const bool hit = blow && (blow->velocity.getLength() >= LEAST_BLOW || blow->spin.getLength() >= LEAST_BLOW);
		// in someone's hands it's being worked on or held up: asked when it's let go and lands.
		// On the bench or at the wheel nothing's asked at all
		if (!m_held.count(id) && !m_driven.count(id) && !pending(id)) {
			if (hit) {
				ask(id, t.id, blow);
			} else if (rest && !t.resting && !inHands(id)) {
				EntitySAO *e = seen.at(id);
				if (!m_rubble.count(id) || !crumble(id, *e, t.id))
					ask(id, t.id, std::nullopt);
			}
		}
		t.resting = rest;
	}
	for (auto it = m_rubble.begin(); it != m_rubble.end();)
		it = m_env.getActiveObject(*it) ? std::next(it) : m_rubble.erase(it);
	if (m_judging && m_answer.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
		const Judging j = std::move(*m_judging);
		m_judging.reset();
		const physics::StructureResult r = m_answer.get();
		const auto e = seen.find(j.object);
		if (e != seen.end() && !m_held.count(j.object) && (j.blow || !inHands(j.object))) {
			ObjectProperties *props = e->second->accessObjectProperties();
			if (!r.settled)
				warningstream << "physics: object " << j.object << " of " << j.question->of.cells.size() << " cells wasn't solved: it stays as built" << std::endl;
			if (r.groups > 1 && std::hash<std::string>{}(props->piece) == j.text) {
				piece::Machine m(m_gamedef);
				m.read(props->piece);
				std::vector<Cut> pieces = cut(m, j.question->of, r, m_gamedef);
				infostream << "physics: object " << j.object << " broke into " << pieces.size() << " (" << r.broken
						<< " joints, " << r.rounds << " solves)" << std::endl;
				Entities entities(m_env, m_gamedef);
				// all new, where they were, moving as it was; only what's in someone's hands stays
				// the entity it is (its grid as it was: the physics has it there)
				const v3f rot = e->second->getRotation(), where = e->second->getBasePosition();
				const bool keep = inHands(j.object);
				if (keep) {
					piece::Machine whole(m_gamedef);
					whole.read(pieces[0].machine.write());
					auto &o = whole.parts().front().object;
					const v3s16 back = floatToInt(pieces[0].by, 1.f);
					o.shift(back);
					entities.store(*e->second, whole);
				}
				for (size_t i = keep ? 1 : 0; i < pieces.size(); i++) {
					EntitySAO &piece = entities.spawn(where + turned(quatOf(rot), pieces[i].by * BS), rot, pieces[i].machine);
					piece.setVelocity(e->second->getVelocity());
					m_rubble.insert(piece.getId());
				}
				if (!keep)
					e->second->markForRemoval();
			}
		}
	}
	if (!m_judging && !m_to_judge.empty()) {
		m_judging = std::move(m_to_judge.front());
		m_to_judge.erase(m_to_judge.begin());
		const std::shared_ptr<StructureQuestion> q = m_judging->question;
		m_answer = std::async(std::launch::async, [q] { return physics::solveStructure(q->of.structure, q->resting, q->load); });
	}
}

void Motion::mapEdited(const MapEditEvent &e)
{
	for (const v3s16 &b : e.modified_blocks)
		m_world->groundChanged(b);
}

void Motion::hold(EntitySAO &obj, bool held)
{
	if (held)
		carry(obj, std::nullopt);
	if (held)
		m_held.insert(obj.getId());
	else
		m_held.erase(obj.getId());
	if (Tracked *t = tracked(obj.getId()))
		m_world->hold(t->id, held);
}

bool Motion::held(const EntitySAO &obj) const
{
	return m_held.count(obj.getId()) != 0;
}

void Motion::carry(EntitySAO &obj, std::optional<float> strength)
{
	if (strength)
		m_carried[obj.getId()] = *strength;
	else
		m_carried.erase(obj.getId());
	if (Tracked *t = tracked(obj.getId()))
		m_world->carry(t->id, strength);
}

bool Motion::carried(const EntitySAO &obj) const
{
	return m_carried.count(obj.getId()) != 0;
}

void Motion::pose(EntitySAO &obj, v3f position, v3f rotation)
{
	const physics::Pose to{ v3d::from(position / BS), quatOf(rotation) };
	if (held(obj)) {
		if (Tracked *t = tracked(obj.getId()))
			m_world->moveTo(t->id, to);
	} else if (carried(obj)) {
		if (Tracked *t = tracked(obj.getId()))
			m_world->pullTo(t->id, to);
	} else {
		throw std::logic_error("Motion::pose: object " + std::to_string(obj.getId()) + " isn't held or carried");
	}
}

void Motion::grab(EntitySAO &obj, u16 who, std::optional<Grab> grab)
{
	const u16 id = obj.getId();
	if (!grab) {
		if (auto it = m_grabbed.find(id); it != m_grabbed.end())
			it->second.erase(who);
		if (Tracked *t = tracked(id))
			m_world->release(t->id, who);
		return;
	}
	const bool fresh = !grabbing(obj, who);
	// a grip's point is where it was first taken: later, only the hand moves
	if (!fresh)
		grab->point = m_grabbed[id][who].point;
	m_grabbed[id][who] = *grab;
	grip(id, who, *grab, fresh);
}

void Motion::pin(EntitySAO &obj, std::optional<std::pair<v3f, v3f>> hinge)
{
	const u16 id = obj.getId();
	std::optional<physics::Pin> pin;
	if (hinge)
		pin = physics::Pin{ v3d::from(hinge->first / BS), hinge->second };
	if (pin)
		m_pinned[id] = *pin;
	else
		m_pinned.erase(id);
	if (Tracked *t = tracked(id))
		m_world->pin(t->id, pin);
}

bool Motion::grabbing(const EntitySAO &obj, u16 who) const
{
	auto it = m_grabbed.find(obj.getId());
	return it != m_grabbed.end() && it->second.count(who);
}

void Motion::grip(u16 object, u16 who, const Grab &g, bool fresh)
{
	Tracked *t = tracked(object);
	if (!t)
		return; // gripped when it's built
	if (fresh)
		m_world->grab(t->id, who, g.point / BS, g.strength);
	m_world->grabTo(t->id, who, v3d::from(g.hand / BS));
}

void Motion::drive(EntitySAO &obj, u16 who, std::optional<physics::Drive> drive)
{
	const u16 id = obj.getId();
	if (drive)
		m_driven[id] = { who, *drive };
	else
		m_driven.erase(id);
	if (Tracked *t = tracked(id))
		m_world->drive(t->id, drive);
}

std::optional<u16> Motion::driver(const EntitySAO &obj) const
{
	auto it = m_driven.find(obj.getId());
	return it == m_driven.end() ? std::nullopt : std::optional<u16>(it->second.who);
}

std::optional<v3f> Motion::seat(u16 object) const
{
	auto it = m_tracked.find(object);
	return it == m_tracked.end() || !it->second.seat ? std::nullopt : std::optional<v3f>(*it->second.seat * BS);
}

std::optional<v3f> Motion::velocity(u16 object) const
{
	auto it = m_tracked.find(object);
	return it == m_tracked.end() ? std::nullopt : std::optional<v3f>(m_world->velocity(it->second.id) * BS);
}

std::optional<float> Motion::mass(u16 object) const
{
	auto it = m_tracked.find(object);
	return it == m_tracked.end() ? std::nullopt : std::optional<float>(m_world->mass(it->second.id));
}

void Motion::upright(EntitySAO &obj, float lift)
{
	Tracked *t = tracked(obj.getId());
	if (!t)
		throw std::invalid_argument("not a machine physics moves");
	m_world->upright(t->id, lift);
}

void Motion::impulse(u16 object, v3f impulse, std::optional<v3f> from)
{
	Tracked *t = tracked(object);
	if (!t)
		throw std::invalid_argument("not a machine physics moves");
	m_world->impulse(t->id, impulse / BS, from ? std::optional<v3d>(v3d::from(*from / BS)) : std::nullopt);
}

} // namespace workshop
