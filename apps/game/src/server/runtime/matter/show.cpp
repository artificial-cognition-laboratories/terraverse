// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/matter/show.h"

#include "src/engine/build/define/content/particles.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/server/server.h"
#include <json/json.h>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

using sandbox::WorldMatter;

namespace {

const float SHOW = 0.5f; // s between spawning particles round players (each lasts as long)
const s16 REACH = 20;    // blocks round a player it's shown
const float SEEN = 16;   // blocks: close enough to have seen a reaction

std::vector<PlayerSAO *> players(Server &server);
std::vector<std::string> seenBy(PlayerSAO *sao);
void tellSeen(Server &server, PlayerSAO *sao, const std::vector<std::string> &ids);
ParticleSpawnerParameters spawner(u16 amount, v3f lo, v3f hi, v3f vlo, v3f vhi, float exp_lo, float exp_hi,
		float size_lo, float size_hi, const std::string &texture, float alpha_from, float alpha_to,
		float scale_from, float scale_to, u8 glow);

} // namespace

MatterShow::MatterShow(Opts o) : m_server(o.server) {}

void MatterShow::join(PlayerSAO *sao)
{
	tellSeen(m_server, sao, seenBy(sao));
}

void MatterShow::step(float dtime, bool stepped)
{
	ServerMatter &m = serverMatterStarted(m_server.world());
	const std::vector<PlayerSAO *> here = players(m_server);
	// what each player saw react, for the wiki
	if (stepped) {
		for (const auto &[p, reaction] : m.world->happened()) {
			const std::string &id = m.table.reactions()[reaction].id;
			for (PlayerSAO *sao : here) {
				if (sao->getBasePosition().getDistanceFrom(v3f(p.x, p.y, p.z) * BS) > SEEN * BS)
					continue;
				std::vector<std::string> seen = seenBy(sao);
				if (std::find(seen.begin(), seen.end(), id) != seen.end())
					continue;
				seen.push_back(id);
				std::sort(seen.begin(), seen.end());
				std::string joined;
				for (const std::string &s : seen)
					joined += (joined.empty() ? "" : ",") + s;
				sao->getMeta().setString("tf_discovered", joined);
				tellSeen(m_server, sao, seen);
			}
		}
	}
	m_show += dtime;
	if (m_show < SHOW)
		return;
	m_show = 0;
	// flames where air burns, smoke where gas isn't air, sparks off glowing solids
	for (PlayerSAO *sao : here) {
		const v3s16 p = floatToInt(sao->getBasePosition(), BS);
		for (const WorldMatter::Awake &a : m.world->awake({ p.X - REACH, p.Y - REACH, p.Z - REACH }, { p.X + REACH, p.Y + REACH, p.Z + REACH })) {
			const v3f at(a.pos.x, a.pos.y, a.pos.z);
			if (burns(a))
				m_server.addParticleSpawner(spawner((u16)std::min(40.0, 8 + std::floor(a.activity / 1500)),
						at + v3f(-0.4f, -0.5f, -0.4f), at + v3f(0.4f, 0.1f, 0.4f), v3f(-0.1f, 0.8f, -0.1f), v3f(0.1f, 1.8f, 0.1f),
						0.25f, 0.6f, 0.8f, 2.2f, "matter_flame.png", 1, 0, 1, 0.3f, 14), nullptr, "", "");
			if (a.vapour >= 0 && a.haze > 0.05 && m.table.substances()[a.vapour].id != "oxygen") {
				const bool steam = m.table.substances()[a.vapour].id == "water";
				m_server.addParticleSpawner(spawner((u16)std::ceil(a.haze * 12),
						at + v3f(-0.5f, 0, -0.5f), at + v3f(0.5f, 0.5f, 0.5f), v3f(-0.1f, 0.4f, -0.1f), v3f(0.1f, 1.0f, 0.1f),
						1.5f, 3, 2, 4.5f, steam ? "matter_steam.png" : "matter_smoke.png", 0.7f, 0, 0.6f, 1.6f, 0), nullptr, "", "");
			}
			if (a.fill >= 0.5 && a.temperature > 900)
				m_server.addParticleSpawner(spawner(3, at + v3f(-0.5f, 0.5f, -0.5f), at + v3f(0.5f, 0.5f, 0.5f),
						v3f(-0.3f, 1, -0.3f), v3f(0.3f, 2, 0.3f), 0.5f, 1.2f, 0.3f, 0.6f, "matter_spark.png", 1, 0, 1, 1, 14),
						nullptr, "", "");
		}
	}
}

namespace {

// The players connected, by their bodies.
std::vector<PlayerSAO *> players(Server &server)
{
	std::vector<PlayerSAO *> out;
	for (RemotePlayer *player : server.getEnv().getPlayers())
		if (PlayerSAO *sao = player->getPlayerSAO(); sao && player->getPeerId() != PEER_ID_INEXISTENT)
			out.push_back(sao);
	return out;
}

// The reactions a player has seen, kept in their meta.
std::vector<std::string> seenBy(PlayerSAO *sao)
{
	std::vector<std::string> ids;
	std::istringstream in(sao->getMeta().getString("tf_discovered"));
	for (std::string id; std::getline(in, id, ',');)
		if (!id.empty())
			ids.push_back(id);
	return ids;
}

void tellSeen(Server &server, PlayerSAO *sao, const std::vector<std::string> &ids)
{
	Json::Value v(Json::arrayValue);
	for (const std::string &id : ids)
		v.append(id);
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	server.setUi(sao->getPlayer(), "discovered", Json::writeString(writer, v));
}

// A particle spawner as Lua's legacy fields made one: positions and velocities in a box, a lifetime and
// size range, a texture fading (alpha) and growing or shrinking (scale).
ParticleSpawnerParameters spawner(u16 amount, v3f lo, v3f hi, v3f vlo, v3f vhi, float exp_lo, float exp_hi,
		float size_lo, float size_hi, const std::string &texture, float alpha_from, float alpha_to,
		float scale_from, float scale_to, u8 glow)
{
	using namespace ParticleParamTypes;
	ParticleSpawnerParameters p;
	p.amount = amount;
	p.time = SHOW;
	p.pos = v3fRangeTween(v3fRange(lo * BS, hi * BS));
	p.vel = v3fRangeTween(v3fRange(vlo * BS, vhi * BS));
	p.exptime = f32RangeTween(f32Range(exp_lo, exp_hi));
	p.size = f32RangeTween(f32Range(size_lo, size_hi));
	p.texture.string = texture;
	p.texture.alpha = f32Tween(alpha_from, alpha_to);
	p.texture.scale = v2fTween(v2f(scale_from), v2f(scale_to));
	p.glow = glow;
	return p;
}

} // namespace
