#include "src/server/runtime/mods/modapi/bodies.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/server.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/server/runtime/mods/modapi/blocks.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include <cmath>
#include <json/json.h>
#include <sstream>

namespace modapi {

namespace {
constexpr double NEAR_MOST = 128; // m: the furthest bodies.near looks
std::map<std::string, float> genesFrom(const std::string &json);
}

Bodies::Bodies(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox),
	m_blocks(o.blocks)
{}

sidecar::Entries Bodies::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [on]: creatures found wild, in every world
		{ Call::BodiesWild, [this](const Args &a) {
			if (creatures::Creatures *all = m_server.terra().creatures.get())
				all->spawner.allow(a.integer(0) != 0);
			return answers::none();
		} },
		// [world, species, x, y, z, genes JSON or nil, health or nil] → its id
		{ Call::BodiesSpawn, [this](const Args &a) {
			const creatures::Creatures *all = m_server.terra().creatures.get();
			const std::string species = a.string(1);
			if (!all || !all->species(species))
				throw Refusal("SPECIES_UNKNOWN", "no mod declares a creature " + species);
			const v3f feet = a.vec(2);
			m_blocks.on(a.string(0), floatToInt(feet, 1));
			const std::map<std::string, float> genes = a.nil(5) ? std::map<std::string, float>{} : genesFrom(a.string(5));
			// a mod's health for it (a boss), over what its size gives
			std::optional<u16> health;
			if (a.size() > 6 && !a.nil(6)) {
				const s64 hp = a.integer(6);
				if (hp < 1 || hp > U16_MAX)
					throw Refusal("ARGUMENT_INVALID", "a body's health is 1 to 65535");
				health = (u16)hp;
			}
			const std::optional<u32> seed = a.nil(7) ? std::nullopt : std::optional<u32>((u32)a.integer(7));
			EntitySAO *made = creatures::Creatures::hatch(m_server.getEnv(),
					{.species = species, .feet = feet * BS, .origin = creatures::Origin::Mod, .genes = genes, .health = health, .seed = seed});
			if (!made)
				throw Refusal("NOT_MADE", "it can't stand there: the land isn't made, or is full");
			return answers::number(made->getId());
		} },
		// [id] → [species, x, y, z, vx, vy, vz, hp, hp max], or nil once it's gone
		{ Call::BodyRead, [this](const Args &a) -> sidecar::Answer {
			EntitySAO *c = creature(a.integer(0));
			if (!c)
				return answers::none();
			const v3f p = c->getBasePosition() / BS, v = c->getVelocity() / BS;
			const std::string species = *creatures::speciesOf(*c);
			const u16 hp = c->getHP(), max = c->accessObjectProperties()->hp_max;
			return [=](sidecar::mp::Writer &w) {
				w.array(9);
				w.string(species);
				w.number(p.X); w.number(p.Y); w.number(p.Z);
				w.number(v.X); w.number(v.Y); w.number(v.Z);
				w.integer(hp);
				w.integer(max);
			};
		} },
		// [id] → { gene: value }, as JSON
		{ Call::BodyGenes, [this](const Args &a) -> sidecar::Answer {
			EntitySAO *c = creature(a.integer(0));
			const auto genes = c ? creatures::genesOf(*c) : std::nullopt;
			if (!genes)
				return answers::none();
			Json::Value out(Json::objectValue);
			for (const auto &[id, value] : *genes)
				out[id] = value;
			Json::StreamWriterBuilder b;
			b["indentation"] = "";
			return answers::string(Json::writeString(b, out));
		} },
		// [id, kind ("free", "chase", "go", "hold"), player, x, y, z, breaks, pace (0 .. 1)]
		{ Call::BodyGoal, [this](const Args &a) {
			EntitySAO *c = creature(a.integer(0));
			if (!c)
				throw Refusal("BODY_GONE", "that body is gone");
			creatures::Goal goal;
			const std::string kind = a.string(1);
			if (kind == "chase") {
				RemotePlayer *p = m_server.getEnv().getPlayer(a.string(2));
				if (!p || !p->getPlayerSAO())
					throw Refusal("PLAYER_GONE", a.string(2) + " isn't here to chase");
				goal.kind = creatures::Goal::Kind::Chase;
				goal.target = p->getPlayerSAO()->getId();
			} else if (kind == "go") {
				goal.kind = creatures::Goal::Kind::Go;
				goal.to = a.vec(3) * BS;
			} else if (kind == "hold") {
				goal.kind = creatures::Goal::Kind::Hold;
			} else if (kind != "free") {
				throw sidecar::mp::Error("a goal is free, chase, go or hold");
			}
			goal.breaks = a.boolean(6);
			goal.pace = (float)a.number(7);
			creatures::drive(*c, goal);
			return answers::none();
		} },
		// [id, amount, player or ""]: hurt by a mod (a trap, a fire it lit), or healed (amount < 0)
		{ Call::BodyHurt, [this](const Args &a) {
			EntitySAO *c = creature(a.integer(0));
			if (!c)
				throw Refusal("BODY_GONE", "that body is gone");
			RemotePlayer *p = a.string(2).empty() ? nullptr : m_server.getEnv().getPlayer(a.string(2));
			PlayerHPChangeReason why(PlayerHPChangeReason::SET_HP);
			why.object = p ? p->getPlayerSAO() : nullptr;
			c->setHP((s32)c->getHP() - (s32)std::lround(a.number(1)), why);
			return answers::none();
		} },
		{ Call::BodyRemove, [this](const Args &a) {
			if (EntitySAO *c = creature(a.integer(0)))
				c->markForRemoval();
			return answers::none();
		} },
		// [world, x, y, z, radius] → the creatures' ids within it
		{ Call::BodiesNear, [this](const Args &a) {
			const v3f at = a.vec(1);
			const double r = std::min(a.number(4), NEAR_MOST);
			const std::string world = a.string(0);
			m_blocks.on(world, floatToInt(at, 1));
			std::vector<ServerActiveObject *> objects;
			m_server.getEnv().getObjectsInsideRadius(objects, at * BS, (float)r * BS, [](ServerActiveObject *o) {
				return o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY && !o->isGone();
			});
			std::vector<double> ids;
			for (ServerActiveObject *o : objects)
				if (creatures::speciesOf(*static_cast<EntitySAO *>(o)))
					ids.push_back(o->getId());
			return [ids = std::move(ids)](sidecar::mp::Writer &w) {
				w.array((u32)ids.size());
				for (double id : ids)
					w.integer((s64)id);
			};
		} },
	};
}

creatures::Heard Bodies::heard()
{
	creatures::Heard all;
	all.hurt = [this](u16 id, u16 hp, s32 damage, u16 by, const std::string &part) {
		m_outbox.post(sidecar::Event::BodyHurt, 5, [&](sidecar::mp::Writer &w) {
			w.integer(id);
			w.integer(hp);
			w.integer(damage);
			w.string(playerOf(by));
			w.string(part);
		});
	};
	all.died = [this](u16 id, u16 by) {
		m_outbox.post(sidecar::Event::BodyDied, 2, [&](sidecar::mp::Writer &w) {
			w.integer(id);
			w.string(playerOf(by));
		});
	};
	all.broke = [this](u16 id, v3s16 p, const std::string &block) {
		m_outbox.post(sidecar::Event::BodyBroke, 6, [&](sidecar::mp::Writer &w) {
			w.integer(id);
			w.string(m_blocks.worldOf(p));
			w.integer(p.X);
			w.integer(p.Y);
			w.integer(p.Z);
			w.string(block);
		});
	};
	return all;
}

EntitySAO *Bodies::creature(s64 id) const
{
	if (id <= 0 || id > 0xffff)
		return nullptr;
	ServerActiveObject *o = m_server.getEnv().getActiveObject((u16)id);
	if (!o || o->isGone() || o->getType() != ACTIVEOBJECT_TYPE_LUAENTITY)
		return nullptr;
	EntitySAO *e = static_cast<EntitySAO *>(o);
	return creatures::speciesOf(*e) ? e : nullptr;
}

std::string Bodies::playerOf(u16 id) const
{
	ServerActiveObject *o = id ? m_server.getEnv().getActiveObject(id) : nullptr;
	if (!o || o->getType() != ACTIVEOBJECT_TYPE_PLAYER)
		return "";
	return static_cast<PlayerSAO *>(o)->getPlayer()->getName();
}

namespace {

std::map<std::string, float> genesFrom(const std::string &json)
{
	Json::CharReaderBuilder b;
	Json::Value v;
	std::string errors;
	std::istringstream in(json);
	if (!Json::parseFromStream(b, in, &v, &errors) || !v.isObject())
		throw sidecar::mp::Error("genes are { id: number }");
	std::map<std::string, float> out;
	for (const std::string &id : v.getMemberNames()) {
		if (!v[id].isNumeric())
			throw sidecar::Refusal("ARGUMENT_INVALID", "the gene " + id + " isn't a number");
		out[id] = v[id].asFloat();
	}
	return out;
}

} // namespace

void Bodies::reset()
{
	if (creatures::Creatures *all = m_server.terra().creatures.get())
		all->spawner.allow(true);
}

} // namespace modapi
