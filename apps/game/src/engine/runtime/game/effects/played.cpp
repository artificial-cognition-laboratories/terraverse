// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/effects/played.h"

#include "library/render/effects/effects.h"
#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/game/effects/wire.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/platform/network/networkpacket.h"
#include <json/json.h>
#include <sstream>

namespace effects_played {

namespace {
// Every player near `at`, by peer.
std::vector<session_t> near(engine::World &world, v3f at);
void send(const engine::People &people, session_t peer, const effects_wire::Message &m);
// Where an object is (nodes), if it's there.
std::optional<v3f> objectAt(engine::World &world, uint16_t object);
} // namespace

std::unique_ptr<Played> Played::boot(Opts o)
{
	auto out = std::unique_ptr<Played>(new Played(o));
	for (const Def &e : o.defs) {
		try {
			Json::Value json;
			std::istringstream is(e.json);
			is >> json;
			effects::bake(effects::read::effect(json, e.name));
		} catch (const std::exception &err) {
			throw BaseException("TypeScript mods: the effect " + e.name + ": " + err.what());
		}
		out->m_defs[e.name] = e.json;
	}
	out->o.defs.clear();
	return out;
}

uint32_t Played::play(Play p)
{
	const auto def = m_defs.find(p.name);
	if (def == m_defs.end())
		throw BaseException("effects: no effect " + p.name + " was declared"); // items' names were checked at boot
	// (an effect that doesn't move needs no id: it's never moved or stopped)
	const bool moves = p.velocity != v3f(0) || p.object;
	const uint32_t id = moves ? m_next++ : 0;
	if (!p.seed)
		p.seed = (m_seed += 0x9e3779b97f4a7c15ull);
	const v3f where = p.object ? objectAt(o.world, p.object).value_or(p.at) : p.at;
	for (const session_t peer : near(o.world, where))
		tell(peer, id, p);
	if (moves)
		m_where[id] = where;
	if (p.object)
		m_held[id] = p;
	return id;
}

void Played::tell(session_t peer, uint32_t id, const Play &p)
{
	if (m_told[peer].insert(p.name).second)
		send(o.world.people, peer, effects_wire::Define{ p.name, m_defs.at(p.name) });
	send(o.world.people, peer, effects_wire::Play{ p.name, id, p.at, p.dir, p.velocity, p.seed, p.object, p.length });
}

void Played::move(uint32_t id, v3f at, v3f dir, v3f velocity)
{
	if (!m_where.count(id))
		return;
	m_where[id] = at;
	for (const session_t peer : near(o.world, at))
		send(o.world.people, peer, effects_wire::Move{ id, at, dir, velocity });
}

void Played::stop(uint32_t id)
{
	const auto it = m_where.find(id);
	if (it == m_where.end())
		return;
	const v3f where = m_held.count(id) ? objectAt(o.world, m_held[id].object).value_or(it->second) : it->second;
	for (const session_t peer : near(o.world, where))
		send(o.world.people, peer, effects_wire::Stop{ id });
	m_where.erase(it);
	m_held.erase(id);
}

void Played::joined(session_t peer)
{
	m_told.erase(peer);
	// what's held by someone now, as it would have been told them
	for (const auto &[id, p] : m_held)
		tell(peer, id, p);
}

namespace {

std::vector<session_t> near(engine::World &world, v3f at)
{
	std::vector<session_t> out;
	for (RemotePlayer *player : world.env->getPlayers()) {
		const PlayerSAO *sao = player->getPlayerSAO();
		if (sao && sao->getBasePosition().getDistanceFrom(at * BS) <= Played::SEEN * BS)
			out.push_back(player->getPeerId());
	}
	return out;
}

std::optional<v3f> objectAt(engine::World &world, uint16_t object)
{
	ServerActiveObject *obj = world.env->getActiveObject(object);
	if (!obj || obj->isGone())
		return std::nullopt;
	return obj->getBasePosition() / BS;
}

void send(const engine::People &people, session_t peer, const effects_wire::Message &m)
{
	NetworkPacket pkt(TOCLIENT_EFFECT, 0, peer);
	effects_wire::write(pkt, m);
	people.send(pkt);
}

} // namespace

} // namespace effects_played
