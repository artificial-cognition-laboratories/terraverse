// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "library/platform/error/error.h"
#include "src/engine/runtime/sim/machines/workshop/errors.gen.h"

#include "src/engine/platform/base/gamedef.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/runtime/sim/machines/piece/frame.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/runtime/sim/machines/workshop/starters.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace workshop {

namespace {

constexpr float AHEAD = 2.5f; // nodes in front a new one's held

const std::string &name(PlayerSAO &who)
{
	return who.getPlayer()->getName();
}

piece::Machine::Part &partOf(piece::Machine &m, u64 part)
{
	piece::Machine::Part *p = m.part(part);
	if (!p)
		err::fail(workshop::errors::PartGone);
	return *p;
}

// A part that's to be sculpted: one made of blocks.
piece::Machine::Part &carved(piece::Machine &m, u64 part)
{
	piece::Machine::Part &p = partOf(m, part);
	if (!p.object.form().empty())
		err::fail(workshop::errors::MadeWhole);
	return p;
}

} // namespace

Workshop::Workshop(const Opts &opts) :
	m_env(opts.env), m_gamedef(opts.gamedef), m_materials(opts.materials), m_entities(opts.env, opts.gamedef), m_library(porting::path_user + DIR_DELIM + "parts", opts.world_path),
	m_designs({ opts.gamedef, opts.materials, opts.designs }),
	m_motion(opts.env, opts.gamedef, opts.materials, opts.field, opts.atlas), m_creative(opts.creative)
{
}

void Workshop::stroke(PlayerSAO &who, u16 id, u64 part, const sculpt::Stroke &s, std::optional<piece::Joint> apart)
{
	if (apart && s.act != sculpt::Act::Add)
		err::fail(workshop::errors::OnlyAddedMakesPart);
	// on the world, or on a machine's part's design in its own grid
	EntitySAO *obj = id ? &m_entities.object(id) : nullptr;
	std::optional<piece::Machine> m;
	v3f there = intToFloat(s.at.node, BS);
	if (obj) {
		m = m_entities.read(*obj);
		there = obj->getBasePosition();
	}
	// (a part of its own grown off one made whole is fine; a fitting too)
	piece::Machine::Part *p = !m ? nullptr : apart || fitting(who) ? &partOf(*m, part) : &carved(*m, part);
	within(who, there, s.size / 16.f + (m ? piece::SIDE * 2 : 0));

	// a seat or an engine is a thing made whole (sprint 73): fitted, not drawn
	if (const std::optional<content_t> f = fitting(who); f && s.act != sculpt::Act::Cut) {
		if (s.act != sculpt::Act::Add)
			err::fail(workshop::errors::FittingWhole);
		if (!m)
			err::fail(workshop::errors::FittingOnObject);
		fit(who, *obj, *m, part, s, *f);
		return;
	}

	// the mirror's plane is the machine's (across its middle): here, the
	// part's own grid's (sprint 73: a part moved in the machine, as one is
	// when room's made on it, mirrored its wheels off the body)
	sculpt::Stroke stroke = s;
	if (p && stroke.mirror)
		stroke.mirror = partMirror(p->pose, *stroke.mirror);
	// adding past a part's grid (its back faces: node 0's least), the grid's
	// moved to make room, and the stroke with it
	if (p && s.act == sculpt::Act::Add && !apart) {
		const std::vector<v3s32> cells = s.cells();
		v3s32 lo(cells[0].X >> 4, cells[0].Y >> 4, cells[0].Z >> 4), hi = lo;
		for (const v3s32 &c : cells)
			for (int a = 0; a < 3; a++) {
				lo[a] = std::min(lo[a], c[a] >> 4);
				hi[a] = std::max(hi[a], c[a] >> 4);
			}
		v3s16 by;
		try {
			by = m->makeRoom(part, lo, hi);
		} catch (const BaseException &) {
			err::fail(workshop::errors::PartTooBig);
		}
		if (by != v3s16(0, 0, 0)) {
			stroke.at.node += by;
			if (stroke.to)
				stroke.to->node += by;
			if (stroke.mirror)
				stroke.mirror->twice += 2 * by[stroke.mirror->axis] * shape::STEPS;
			m_history.shift(m->id(), part, by);
		}
	}
	Map &map = p ? p->object.design().map() : m_env.getMap();
	bool valid;
	const MapNode pointed = map.getNode(stroke.at.node, &valid);
	if (!valid)
		err::fail(workshop::errors::NotLoaded);

	// what's placed or painted: the block held, else the material pointed at
	content_t material = CONTENT_IGNORE;
	if (s.act != sculpt::Act::Cut) {
		material = held(who);
		if (material == CONTENT_IGNORE && m_gamedef->ndef()->get(pointed).drawtype == NDT_NORMAL)
			material = pointed.getContent();
		if (material == CONTENT_IGNORE)
			err::fail(workshop::errors::NothingToPlace);
	}
	if (apart && !m) {
		// drawn on the world: a new object, of what's drawn, where it is
		const std::vector<v3s32> cells = s.cells();
		v3s32 least(cells[0].X >> 4, cells[0].Y >> 4, cells[0].Z >> 4);
		for (const v3s32 &c : cells)
			for (int a = 0; a < 3; a++)
				least[a] = std::min(least[a], c[a] >> 4);
		piece::Object o(m_gamedef);
		std::map<v3s16, shape::Shape> nodes;
		for (const v3s32 &c : cells) {
			const v3s32 l = c - least * 16;
			const v3s16 n(l.X >> 4, l.Y >> 4, l.Z >> 4);
			if (n.X >= piece::SIDE || n.Y >= piece::SIDE || n.Z >= piece::SIDE)
				err::fail(workshop::errors::TooBigToStart);
			nodes[n].set(v3s16(l.X & 15, l.Y & 15, l.Z & 15), true);
		}
		for (const auto &[n, cut] : nodes) {
			o.design().map().setNode(n, MapNode(material));
			o.design().map().setShape(n, cut);
		}
		o.build();
		piece::Machine made(m_gamedef);
		made.add({ std::move(o), piece::Pose{ v3s32(0), 0 } });
		// its front the way its maker faces, to the nearest of its grid's
		// level axes (its grid is the world's)
		const f32 yaw = who.getRotation().Y * core::DEGTORAD;
		const v3f look(-std::sin(yaw), 0, std::cos(yaw));
		made.setFront(std::abs(look.X) > std::abs(look.Z) ? v3s16(look.X > 0 ? 1 : -1, 0, 0)
				: v3s16(0, 0, look.Z > 0 ? 1 : -1));
		m_entities.spawn(intToFloat(v3s16(least.X, least.Y, least.Z), BS), v3f(0), made); // physics lets it fall
		actionstream << "workshop: " << name(who) << " drew machine " << made.id() << " on the world" << std::endl;
		return;
	}
	if (apart) {
		// its own part, and its mirror's another (a pair of wheels)
		const piece::Joint joint = *apart;
		const piece::Machine::Face face{ part, s.at, s.normal };
		sculpt::Stroke one = s;
		one.mirror.reset();
		m->grow(face, one.cells(), material, joint);
		if (const std::optional<sculpt::Stroke::Mirror> &mirror = stroke.mirror) {
			std::vector<v3s32> other = one.cells();
			for (v3s32 &c : other)
				c[mirror->axis] = mirror->twice - 1 - c[mirror->axis];
			sculpt::Stroke across = one;
			across.normal[mirror->axis] = -across.normal[mirror->axis];
			const v3s32 at = sculpt::world(s.at);
			v3s32 mirrored = at;
			mirrored[mirror->axis] = mirror->twice - 1 - at[mirror->axis];
			m->grow({ part, sculpt::local(mirrored), across.normal }, other, material, joint);
		}
		m_entities.store(*obj, *m);
		actionstream << "workshop: " << name(who) << " grew a part (" << piece::JOINTS[size_t(joint)].id
				<< ") on machine " << m->id() << std::endl;
		return;
	}
	sculpt::Edit edit = sculpt::Sculptor(map).apply(stroke, material,
			p ? std::optional<VoxelArea>(piece::Piece::area()) : std::nullopt);
	if (m) {
		m->build(); // creative: nothing's left to make
		m_entities.store(*obj, *m);
	}
	m_history.record(name(who), { m ? m->id() : 0, part, std::move(edit) });
	actionstream << "workshop: " << name(who) << " " << sculpt::KINDS[size_t(s.tool)].id << " stroke on "
			<< (m ? "machine " + std::to_string(m->id()) : std::string("the world")) << std::endl;
}

void Workshop::undo(PlayerSAO &who)
{
	const std::optional<sculpt::History::Entry> last = m_history.pop(name(who));
	if (!last)
		err::fail(workshop::errors::NothingToUndo);
	if (!last->machine) {
		last->edit.restore(m_env.getMap());
		return;
	}
	EntitySAO *obj = m_entities.find(who, last->machine);
	if (!obj)
		err::fail(workshop::errors::ObjectGone);
	piece::Machine m = m_entities.read(*obj);
	last->edit.restore(partOf(m, last->part).object.design().map());
	m.build();
	m_entities.store(*obj, m);
}

u16 Workshop::start(PlayerSAO &who)
{
	const content_t material = held(who);
	if (material == CONTENT_IGNORE)
		err::fail(workshop::errors::HoldABlock);
	const f32 yaw = who.getRotation().Y * core::DEGTORAD;
	const v3f at = who.getEyePosition() + v3f(-std::sin(yaw), 0, std::cos(yaw)) * AHEAD * BS - v3f(0, 0.5f * BS, 0);
	bool valid;
	if (!m_gamedef->ndef()->get(m_env.getMap().getNode(floatToInt(at, BS), &valid)).buildable_to || !valid)
		err::fail(workshop::errors::NoRoomInFront);
	piece::Machine m(m_gamedef);
	piece::Object o(m_gamedef);
	o.design().map().setNode({ 0, 0, 0 }, MapNode(material));
	o.build();
	m.add({ std::move(o), piece::Pose{ v3s32(0), 0 } });
	EntitySAO &obj = m_entities.spawn(at, v3f(0, who.getRotation().Y, 0), m);
	m_motion.hold(obj, true); // made held: it floats in front of them till it's let go
	actionstream << "workshop: " << name(who) << " made machine " << m.id() << std::endl;
	return obj.getId();
}

void Workshop::hold(PlayerSAO &who, u16 id, Grip grip)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	m_motion.hold(obj, grip == Grip::Still);
	m_motion.carry(obj, grip == Grip::Carried
			? std::optional<float>(m_creative(name(who)) ? STRENGTH_CREATIVE : STRENGTH) : std::nullopt);
	static const char *const SAID[] = { " lets go of", " holds", " carries" };
	actionstream << "workshop: " << name(who) << SAID[u8(grip)] << " object " << id << std::endl;
}

void Workshop::pose(PlayerSAO &who, u16 id, v3f position, v3f rotation)
{
	auto finite = [](v3f v) { return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z); };
	if (!finite(position) || !finite(rotation))
		err::fail(workshop::errors::BadRequest, { .detail = "That's not a pose" });
	EntitySAO &obj = m_entities.object(id);
	// the holder sends poses ~20 times a second: one sent before they let
	// go can arrive after; it's moot, not an error (the physics has it now)
	if (!m_motion.held(obj) && !m_motion.carried(obj))
		return;
	within(who, position, piece::SIDE * 2);
	const v3f turned(wrapDegrees_0_360(rotation.X), wrapDegrees_0_360(rotation.Y), wrapDegrees_0_360(rotation.Z));
	if (m_motion.held(obj)) { // still: it's put there; carried, it's pulled there
		obj.setVelocity(v3f(0));
		obj.moveTo(position, true);
		obj.setRotation(turned);
	}
	m_motion.pose(obj, position, turned);
}

void Workshop::push(PlayerSAO &who, u16 id, v3f impulse)
{
	// at most a person's push over a packet's worth of time, late or not
	constexpr float MOST = 600 * 0.25f; // N·s
	// creative: m/s² over that packet's time, well past a wheel's rolling
	// resistance (0.2 m/s²)
	constexpr float CREATIVE_PUSH = 2 * 0.25f;
	if (!std::isfinite(impulse.X) || !std::isfinite(impulse.Y) || !std::isfinite(impulse.Z))
		err::fail(workshop::errors::BadRequest, { .detail = "That's not a push" });
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	if (m_motion.held(obj) || m_motion.carried(obj) || !m_motion.velocity(id))
		return; // in someone's hands, or not moved by physics
	// pushing along, a person doesn't lift what they lean on: only from
	// under it (their head below its middle) is a push up
	const v3f from = who.getBasePosition() + v3f(0, BS, 0); // their middle
	if (who.getBasePosition().Y + 1.6f * BS > obj.getBasePosition().Y)
		impulse.Y = std::min(impulse.Y, 0.f);
	// in creative anything rolls: as hard as gets it going at a walk
	const float most = m_creative(name(who)) ? std::max(MOST, *m_motion.mass(id) * CREATIVE_PUSH) : MOST;
	const float l = impulse.getLength();
	if (!(l > 0))
		return;
	m_motion.impulse(id, (l > most ? impulse * (most / l) : impulse) * BS, from);
}

void Workshop::grab(PlayerSAO &who, u16 id, std::optional<std::pair<v3f, v3f>> grip)
{
	EntitySAO &obj = m_entities.object(id);
	if (!grip) {
		m_motion.grab(obj, who.getId(), std::nullopt);
		return;
	}
	const auto finite = [](v3f v) { return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z); };
	if (!finite(grip->first) || !finite(grip->second))
		err::fail(workshop::errors::BadRequest, { .detail = "That's not a grip" });
	if (m_motion.held(obj) || m_motion.carried(obj) || !m_motion.velocity(id))
		return; // in someone's hands, or not moved by physics
	// the hand within reach (a grip can't pull from across the world), and
	// the point, when it's taken, where they can touch it
	within(who, grip->second, 1);
	const bool fresh = !m_motion.grabbing(obj, who.getId());
	if (fresh) {
		v3f at = grip->first;
		piece::frame(obj.getBasePosition(), obj.getRotation()).transformVect(at);
		within(who, at, 1);
		actionstream << "workshop: " << name(who) << " grabs object " << id << std::endl;
	}
	m_motion.grab(obj, who.getId(), Motion::Grab{ grip->first, grip->second, STRENGTH });
}

void Workshop::drive(PlayerSAO &who, u16 id, std::optional<physics::Drive> drive)
{
	EntitySAO &obj = m_entities.object(id);
	const std::optional<u16> driver = m_motion.driver(obj);
	if (!drive) {
		if (driver == who.getId()) {
			m_motion.drive(obj, who.getId(), std::nullopt);
			who.setDriving(std::nullopt);
			actionstream << "workshop: " << name(who) << " gets up from object " << id << std::endl;
		}
		return;
	}
	if (driver && *driver != who.getId())
		err::fail(workshop::errors::BeingDriven);
	if (!driver) {
		const std::optional<v3f> seat = m_motion.seat(id);
		if (!seat)
			err::fail(workshop::errors::NoSeat);
		v3f at = *seat;
		piece::frame(obj.getBasePosition(), obj.getRotation()).transformVect(at);
		within(who, at, 1);
		actionstream << "workshop: " << name(who) << " drives object " << id << std::endl;
	}
	if (m_motion.held(obj) || m_motion.carried(obj))
		err::fail(workshop::errors::Held);
	who.setDriving(id);
	m_motion.drive(obj, who.getId(), drive);
}

void Workshop::hollow(PlayerSAO &who, u16 id, u64 part, int thickness)
{
	if (thickness < 1 || thickness > sculpt::MAX_SIZE)
		err::fail(workshop::errors::WallRange);
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	sculpt::Edit edit = sculpt::Sculptor(carved(m, part).object.design().map()).hollow(piece::Piece::area(), thickness);
	if (edit.was.empty())
		err::fail(workshop::errors::NothingToHollow);
	m.build();
	m_entities.store(obj, m);
	m_history.record(name(who), { m.id(), part, std::move(edit) });
}

void Workshop::round(PlayerSAO &who, u16 id, u64 part, int radius)
{
	// a ball's offsets are checked round each sixteenth near the surface:
	// a block's radius at most keeps it quick
	if (radius < 1 || radius > shape::STEPS)
		err::fail(workshop::errors::RoundingRange);
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	sculpt::Edit edit = sculpt::Sculptor(carved(m, part).object.design().map()).round(piece::Piece::area(), radius);
	if (edit.was.empty())
		err::fail(workshop::errors::NothingToRound);
	m.build();
	m_entities.store(obj, m);
	m_history.record(name(who), { m.id(), part, std::move(edit) });
}

void Workshop::relink(PlayerSAO &who, u16 id, u64 a, u64 b, std::optional<piece::Joint> joint,
		const std::optional<piece::Machine::Face> &at, std::optional<piece::Spring> spring)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	partOf(m, a);
	partOf(m, b);
	if (a == b)
		err::fail(workshop::errors::JoinToItself);
	if (joint) {
		m.relink(a, b, *joint, at);
		if (spring)
			m.tune(a, b, *spring);
	} else {
		m.unlink(a, b);
	}
	m_entities.store(obj, m);
	actionstream << "workshop: " << name(who) << " set a joint on machine " << m.id() << " to "
			<< (joint ? piece::JOINTS[size_t(*joint)].id : "none") << std::endl;
}

void Workshop::join(PlayerSAO &who, u16 a, const piece::Machine::Face &on_a, u16 b, const piece::Machine::Face &on_b,
		piece::Joint joint, u8 spin)
{
	if (a == b)
		err::fail(workshop::errors::JoinToItself);
	EntitySAO &into = m_entities.object(a), &from = m_entities.object(b);
	within(who, into.getBasePosition(), piece::SIDE * 2);
	within(who, from.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(into), other = m_entities.read(from);
	partOf(m, on_a.part);
	partOf(other, on_b.part);
	m.join(on_a, std::move(other), on_b, joint, spin);
	m_entities.store(into, m);
	from.markForRemoval();
	actionstream << "workshop: " << name(who) << " joined object " << b << " onto " << a << " ("
			<< piece::JOINTS[size_t(joint)].id << ")" << std::endl;
}

void Workshop::upright(PlayerSAO &who, u16 id)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	const piece::Machine m = m_entities.read(obj);
	const std::optional<aabb3f> box = m.built();
	if (!box)
		err::fail(workshop::errors::NothingBuilt);
	// lifted clear of where it lies whichever way it's turned
	const v3f size = box->getExtent();
	m_motion.upright(obj, std::max({ size.X, size.Y, size.Z }) / 2 + 0.5f);
	actionstream << "workshop: " << name(who) << " set object " << id << " upright" << std::endl;
}

void Workshop::detach(PlayerSAO &who, u16 id, u64 part)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	if (m.parts().size() < 2)
		err::fail(workshop::errors::AlreadyOnePart);
	piece::Machine::Part p = m.take(part);
	// where it was: the machine's frame, then the part's in it
	const core::matrix4 world = piece::frame(obj.getBasePosition(), obj.getRotation()) * p.pose.matrix();
	p.pose = piece::Pose{ v3s32(0), 0 };
	piece::Machine alone(m_gamedef);
	alone.add(std::move(p));
	m_entities.store(obj, m);
	m_entities.spawn(world.getTranslation(), -getPitchYawRoll(world), alone); // physics lets it fall
}

void Workshop::socket(PlayerSAO &who, u16 id, const piece::Machine::Face &face, piece::Joint joint,
		const std::optional<sculpt::Stroke::Mirror> &mirror)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	partOf(m, face.part);
	m.socket(face, joint);
	if (mirror)
		m.socket(m.mirrored(face, mirror->axis, mirror->twice), joint);
	m_entities.store(obj, m);
	actionstream << "workshop: " << name(who) << " made a " << piece::JOINTS[size_t(joint)].id
			<< " socket on machine " << m.id() << std::endl;
}

void Workshop::unsocket(PlayerSAO &who, u16 id, u64 socket)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	m.unsocket(socket);
	m_entities.store(obj, m);
}

void Workshop::plug(PlayerSAO &who, u16 a, u64 socket, u16 b, const piece::Machine::Face &on_b, u8 spin)
{
	if (a == b)
		err::fail(workshop::errors::PlugIntoItself);
	EntitySAO &into = m_entities.object(a), &from = m_entities.object(b);
	within(who, into.getBasePosition(), piece::SIDE * 2);
	within(who, from.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(into), other = m_entities.read(from);
	partOf(other, on_b.part);
	if (std::none_of(m.sockets().begin(), m.sockets().end(), [&](const piece::Machine::Socket &k) { return k.id == socket; }))
		err::fail(workshop::errors::SocketTaken);
	const auto &parts = other.parts();
	const size_t index = std::find_if(parts.begin(), parts.end(),
			[&](const piece::Machine::Part &p) { return p.object.id() == on_b.part; }) - parts.begin();
	m_plugged[name(who)] = { other.write(), index, on_b, spin };
	m.plug(socket, std::move(other), on_b, spin);
	m_entities.store(into, m);
	from.markForRemoval();
	actionstream << "workshop: " << name(who) << " plugged object " << b << " into " << a << std::endl;
}

void Workshop::plugAgain(PlayerSAO &who, u16 a, u64 socket)
{
	if (!m_creative(name(who)))
		err::fail(workshop::errors::CreativeOnly, { .detail = "another of the same is made from nothing" });
	const auto last = m_plugged.find(name(who));
	if (last == m_plugged.end())
		err::fail(workshop::errors::PlugSomethingFirst);
	EntitySAO &into = m_entities.object(a);
	within(who, into.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(into);
	if (std::none_of(m.sockets().begin(), m.sockets().end(), [&](const piece::Machine::Socket &k) { return k.id == socket; }))
		err::fail(workshop::errors::SocketTaken);
	piece::Machine other(m_gamedef);
	other.read(last->second.machine);
	other.renew();
	piece::Machine::Face face = last->second.face;
	face.part = other.parts().at(last->second.part).object.id();
	m.plug(socket, std::move(other), face, last->second.spin);
	m_entities.store(into, m);
	actionstream << "workshop: " << name(who) << " plugged another into " << a << std::endl;
}

void Workshop::remove(PlayerSAO &who, u16 id, u64 part)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	partOf(m, part);
	m.take(part);
	m_entities.store(obj, m); // its last part gone, it is
}

void Workshop::save(PlayerSAO &who, u16 id, u64 part, const std::string &as)
{
	if (!Library::named(as))
		err::fail(workshop::errors::BadPartName);
	const piece::Machine m = m_entities.read(m_entities.object(id));
	if (!m.part(part))
		err::fail(workshop::errors::PartGone);
	m_library.save(name(who), as, Blueprint{ { { v3s16(0), m.extract(part).write() } } });
}

void Workshop::forget(PlayerSAO &who, const std::string &as)
{
	try {
		m_library.remove(name(who), as);
	} catch (const std::out_of_range &) {
		const std::vector<std::string> starters = starterNames();
		if (std::find(starters.begin(), starters.end(), as) != starters.end())
			err::fail(workshop::errors::StarterPartStays, { .detail = as });
		err::fail(workshop::errors::NoSuchPart, { .detail = as });
	}
}

Blueprint Workshop::blueprintOf(PlayerSAO &who, const std::string &as) const
{
	try {
		return m_library.load(name(who), as);
	} catch (const std::out_of_range &) {
	}
	// a starter part (sprint 76), if they've none of theirs so named
	try {
		return Blueprint{ { { v3s16(0), starter(m_gamedef, as).write() } } };
	} catch (const std::out_of_range &) {
		err::fail(workshop::errors::NoSuchPart, { .detail = as });
	} catch (const std::runtime_error &e) {
		err::fail(workshop::errors::StarterUnreadable, { .detail = as, .cause = std::current_exception() });
	}
}

std::vector<std::string> Workshop::blueprints(const std::string &player) const
{
	std::vector<std::string> out = m_library.names(player);
	for (const std::string &s : starterNames())
		if (std::find(out.begin(), out.end(), s) == out.end())
			out.push_back(s);
	return out;
}

size_t Workshop::copy(PlayerSAO &who, u16 id, u64 part)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	const piece::Machine m = m_entities.read(obj);
	if (!m.part(part))
		err::fail(workshop::errors::PartGone);
	const piece::Machine copied = m.extract(part);
	m_clipboard[name(who)] = copied.write();
	return copied.parts().size();
}

u16 Workshop::paste(PlayerSAO &who)
{
	if (!m_creative(name(who)))
		err::fail(workshop::errors::CreativeOnly, { .detail = "a copy is made from nothing" });
	const auto clip = m_clipboard.find(name(who));
	if (clip == m_clipboard.end())
		err::fail(workshop::errors::CopyFirst);
	return spawnHeld(who, clip->second);
}

u16 Workshop::take(PlayerSAO &who, const std::string &as)
{
	if (!m_creative(name(who)))
		err::fail(workshop::errors::CreativeOnly, { .detail = "a part from the library is made from nothing" });
	const Blueprint blueprint = blueprintOf(who, as);
	// a blueprint of several machines (none are made so now) is placed, not carried
	if (blueprint.parts.size() != 1)
		err::fail(workshop::errors::SeveralObjects, { .detail = as });
	m_clipboard[name(who)] = blueprint.parts.front().machine;
	return spawnHeld(who, blueprint.parts.front().machine);
}

u16 Workshop::pull(PlayerSAO &who, u16 id, u64 part)
{
	EntitySAO &obj = m_entities.object(id);
	within(who, obj.getBasePosition(), piece::SIDE * 2);
	piece::Machine m = m_entities.read(obj);
	const piece::Machine::Part *p = m.part(part);
	if (!p)
		err::fail(workshop::errors::PartGone);
	if (m.parts().front().object.id() == part)
		err::fail(workshop::errors::HangsFromPart);
	// where its first part was: the machine's frame, moved to that part
	// (extract keeps its turn, moves its corner to the copy's)
	const core::matrix4 world = piece::frame(obj.getBasePosition(), obj.getRotation())
			* piece::Pose{ p->pose.offset, 0 }.matrix();
	piece::Machine off = m.pull(part);
	m_entities.store(obj, m);
	EntitySAO &out = m_entities.spawn(world.getTranslation(), -getPitchYawRoll(world), off);
	m_motion.hold(out, true); // where it was, till they carry it off
	actionstream << "workshop: " << name(who) << " pulled " << off.parts().size() << " parts off object " << id
			<< std::endl;
	return out.getId();
}

u16 Workshop::spawnHeld(PlayerSAO &who, const std::string &text)
{
	const f32 yaw = who.getRotation().Y * core::DEGTORAD;
	const v3f at = who.getEyePosition() + v3f(-std::sin(yaw), 0, std::cos(yaw)) * AHEAD * BS - v3f(0, 0.5f * BS, 0);
	piece::Machine m(m_gamedef);
	m.read(text);
	m.renew();
	m.build();
	EntitySAO &obj = m_entities.spawn(at, v3f(0, who.getRotation().Y, 0), m);
	m_motion.hold(obj, true); // floats in front of them till they carry it off
	actionstream << "workshop: " << name(who) << " pasted machine " << m.id() << std::endl;
	return obj.getId();
}

void Workshop::place(PlayerSAO &who, const std::string &as, v3s16 at)
{
	within(who, intToFloat(at, BS), 0);
	const Blueprint blueprint = blueprintOf(who, as);
	bool valid;
	if (!m_gamedef->ndef()->get(m_env.getMap().getNode(at, &valid)).buildable_to || !valid)
		err::fail(workshop::errors::NotOpen);
	for (const Blueprint::Part &part : blueprint.parts) {
		piece::Machine m(m_gamedef);
		m.read(part.machine);
		m.renew();
		// TEMP: 2026-10-29: built whole, as creative is: in survival it's
		// placed unbuilt, what's left to make, with the survival tools
		m.build();
		m_entities.spawn(intToFloat(at + part.offset, BS), v3f(0), m);
	}
}

void Workshop::stand(PlayerSAO &who, const std::string &item, v3s16 at)
{
	if (!m_creative(name(who)))
		err::fail(workshop::errors::CreativeOnly, { .detail = "making one isn't in the game yet" });
	within(who, intToFloat(at, BS), 0);
	const u16 id = stand(item, at, who.getRotation().Y, who.getBasePosition() / BS);
	actionstream << "workshop: " << name(who) << " placed " << item << " as object " << id << std::endl;
}

u16 Workshop::stand(const std::string &item, v3s16 at, f32 facing, std::optional<v3f> feet)
{
	piece::Machine m = m_designs.make(item);
	std::optional<aabb3f> box; // nodes, its own
	for (const piece::Machine::Part &p : m.parts()) {
		const std::optional<aabb3f> f = m.filled(p.object.id());
		if (!f)
			continue;
		for (const v3f &c : { f->MinEdge, f->MaxEdge }) {
			const v3f q = p.pose.apply((c + v3f(0.5f)) * shape::STEPS) / shape::STEPS - v3f(0.5f);
			if (box)
				box->addInternalPoint(q);
			else
				box = aabb3f(q);
		}
	}
	if (!box)
		err::fail(workshop::errors::NothingOfIt);
	// its middle where they point, or far enough ahead that its back's clear of them
	const f32 yaw = facing * core::DEGTORAD;
	const v3f ahead(-std::sin(yaw), 0, std::cos(yaw)), right(std::cos(yaw), 0, std::sin(yaw));
	const v3f half = box->getExtent() / 2, centre = box->getCenter();
	v3f middle = v3f::from(at);
	if (feet)
		middle = *feet + ahead * std::max((middle - *feet).dotProduct(ahead), half.Z + 1);
	// on the highest ground under it, with room above that
	constexpr s16 CLIMB = 4;
	const auto solid = [&](v3s16 p) {
		bool valid;
		const MapNode n = m_env.getMap().getNode(p, &valid);
		if (!valid)
			err::fail(workshop::errors::NotLoaded);
		return m_gamedef->ndef()->get(n).walkable;
	};
	const auto under = [&](s16 y) {
		for (f32 x = -half.X; x <= half.X + 0.49f; x += 0.5f)
			for (f32 z = -half.Z; z <= half.Z + 0.49f; z += 0.5f) {
				const v3f p = middle + right * x + ahead * z;
				if (solid(v3s16(std::floor(p.X + 0.5f), y, std::floor(p.Z + 0.5f))))
					return true;
			}
		return false;
	};
	s16 floor = at.Y;
	while (under(floor))
		if (++floor > at.Y + CLIMB)
			err::fail(workshop::errors::NoRoom);
	for (s16 y = floor; y < floor + box->getExtent().Y; y++)
		if (under(y))
			err::fail(workshop::errors::NoRoom);
	middle.Y = floor - 0.5f - box->MinEdge.Y + 0.05f; // a little up: it settles
	const v3f origin = middle - right * centre.X - ahead * centre.Z;
	return m_entities.spawn(origin * BS, v3f(0, facing, 0), m).getId();
}

void Workshop::within(PlayerSAO &who, v3f there, float extra) const
{
	if (who.getEyePosition().getDistanceFrom(there) > (sculpt::REACH + extra) * BS)
		err::fail(workshop::errors::OutOfReach);
}

sculpt::Stroke::Mirror partMirror(const piece::Pose &pose, const sculpt::Stroke::Mirror &m)
{
	// the machine's axis in the part's grid, and a point on the plane there
	v3f along(0, 0, 0), on(0, 0, 0);
	along[m.axis] = 1;
	on[m.axis] = m.twice / 2.f;
	const v3f d = pose.unapply(along) - pose.unapply(v3f(0, 0, 0));
	int axis = 0;
	for (int a = 1; a < 3; a++)
		if (std::abs(d[a]) > std::abs(d[axis]))
			axis = a;
	return { axis, s32(std::lround(pose.unapply(on)[axis] * 2)) };
}

std::optional<content_t> Workshop::fitting(PlayerSAO &who) const
{
	const content_t c = held(who);
	const Material *mat = c == CONTENT_IGNORE ? nullptr : m_materials.get(c);
	if (!mat || mat->role == Role::None)
		return std::nullopt;
	return c;
}

void Workshop::fit(PlayerSAO &who, EntitySAO &obj, piece::Machine &m, u64 part, const sculpt::Stroke &s,
		content_t fitting)
{
	// a part of its own, one block, set flat on the face at whatever
	// sixteenth it's at (a plate's top, not the next whole block), welded
	// there; across the face, on the part's block grid
	const piece::Machine::Part &from = partOf(m, part);
	const v3s32 corner = fittingCorner(sculpt::world(s.at), s.normal);
	// facing the way they look, in the part's grid (the fitting's is turned as it)
	const f32 yaw = who.getRotation().Y * core::DEGTORAD;
	core::matrix4 into;
	(piece::frame(obj.getBasePosition(), obj.getRotation()) * from.pose.matrix()).getInverse(into);
	const u8 facedir = facedirOf(into.rotateAndScaleVect(v3f(-std::sin(yaw), 0, std::cos(yaw))));
	// a part turned on its side has no level way for it to face (a seat's set level)
	if (std::abs(from.pose.matrix().rotateAndScaleVect(v3f::from(facing2(facedir))).normalize().Y) > 0.5f)
		err::fail(workshop::errors::PartOnSide);
	piece::Object o(m_gamedef);
	o.design().map().setNode({ 0, 0, 0 }, MapNode(fitting, 0, facedir));
	o.build();
	const u64 id = o.id();
	const piece::Pose pose{ from.pose.offset + piece::turn(from.pose.turn).apply(corner), from.pose.turn };
	m.add({ std::move(o), pose });
	m.relink(part, id, piece::Joint::Fixed, piece::Machine::Face{ part, s.at, s.normal });
	m_entities.store(obj, m);
	actionstream << "workshop: " << name(who) << " fitted " << m_gamedef->ndef()->get(fitting).name
			<< " on machine " << m.id() << std::endl;
}

content_t Workshop::held(PlayerSAO &who) const
{
	ItemStack selected;
	const ItemStack stack = who.getWieldedItem(&selected);
	content_t id;
	const NodeDefManager *ndef = m_gamedef->ndef();
	if (stack.empty() || !ndef->getId(stack.name, id) || ndef->get(id).drawtype != NDT_NORMAL)
		return CONTENT_IGNORE;
	return id;
}

} // namespace workshop
