// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

/*
	Standing on the planet (an atlas world): where players start, getting out
	of the seam, and travel between its bodies. They were tf_planet's, in Lua,
	until sprint 119: each is the planet's own mechanism, and a mod only
	decides when to use one (the /travel command is policy; landing isn't).

	The seam is every node that is no cell, between the planet's regions: a
	wall nothing passes, never drawn (builtin/game/planet.lua registers it).
	Nobody belongs there, so one found in it (saved there, or a client's own
	position sent before the server placed it) starts again at the spawn,
	before anything else asks the planet where they are.
*/

#include "src/engine/runtime/state/terra.h"
#include "src/engine/engine.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/world/servermap.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/build/make/mapgen.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "library/universe/space/system/system.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace {

const float HOLD = 1.5f; // s on the travel screen after arriving, for the blocks round them to reach the client
const s16 REACH = 32;    // nodes round a landing made before it

// The node of the cell at a place on a body, `layer` up; none above its atlas.
std::optional<v3s16> nodeAt(engine::World &world, int body, double lat, double lon, s32 layer)
{
	const terragen::Atlas &atlas = world.atlas->body(body);
	if (layer >= atlas.params().height)
		return std::nullopt;
	const double r = atlas.params().radius + layer + 0.5;
	if (r <= 0)
		return std::nullopt;
	const planet::Atlas::Cell c(body, atlas.locate({ r * std::cos(lat) * std::cos(lon), r * std::sin(lat),
			r * std::cos(lat) * std::sin(lon) }));
	const planet::Atlas::Node n = world.pager->node(c, world.uptime); // its tile put in the window
	return v3s16(n.x, n.y, n.z);
}

// Where one stands at a place (degrees): none where no one spawns (the sea, a lake, a river).
std::optional<v3s16> standAt(engine::World &world, int body, double lat, double lon)
{
	const s16 level = world.emerge->getSpawnLevelAt(body, lat * M_PI / 180, lon * M_PI / 180);
	if (level >= MAX_MAP_GENERATION_LIMIT)
		return std::nullopt;
	return nodeAt(world, body, lat * M_PI / 180, lon * M_PI / 180, level + 1);
}

// On land, nearest the equator, from `west` east to `east`. Searched on the half degree:
// whole degrees put it on the equator (the tiles' edge row) and on every 15° (the
// segments' edges, whose columns narrow with depth).
std::optional<v3s16> search(engine::World &world, int body, double west, double east)
{
	for (int band = 0; band <= 60; band += 5) {
		const std::vector<double> lats = band == 0 ? std::vector<double>{ 0.5 } :
				std::vector<double>{ band + 0.5, -band - 0.5 };
		for (double lat : lats)
			for (double lon = west; lon <= east; lon += 2)
				if (auto n = standAt(world, body, lat, lon))
					return n;
	}
	return std::nullopt;
}

PlayerPhysicsOverride held(PlayerPhysicsOverride p)
{
	p.speed = 0;
	p.jump = 0;
	p.gravity = 0;
	return p;
}

} // namespace

int terraBody(engine::World &world, const std::string &id)
{
	if (!world.atlas)
		return -1;
	const std::vector<terragen::BodyWorld> &worlds = world.bodies;
	for (size_t b = 0; b < worlds.size(); b++)
		if (worlds[b].id == id)
			return (int)b;
	return -1;
}

std::optional<v3s16> terraLanding(engine::World &world, int body, std::optional<std::pair<double, double>> near)
{
	if (!near) {
		// a body that faces its star starts on the ring between day and night, on either
		// side (longitude 0 is under the star), if the ring has land at all
		if (world.bodies.at(body).code.processes.facing_star) {
			if (auto n = search(world, body, 72.5, 90.5))
				return n;
			if (auto n = search(world, body, 270.5, 288.5))
				return n;
		}
		return search(world, body, 0.5, 359.5);
	}
	// the place itself, else the nearest in rings round it, a degree apart, out to 30°
	const auto [lat, lon] = *near;
	for (int ring = 0; ring <= 30; ring++) {
		for (int step = 0; step < std::max(1, ring * 8); step++) {
			const double a = ring == 0 ? 0 : (double)step / (ring * 8) * 2 * M_PI;
			const double la = std::clamp(lat + ring * std::sin(a), -85.0, 85.0);
			if (auto n = standAt(world, body, la, lon + ring * std::cos(a)))
				return n;
		}
	}
	return std::nullopt;
}

v3f terraSpawn(engine::World &world)
{
	const std::optional<v3s16> n = terraLanding(world, planet::Atlas::HOME, std::nullopt);
	if (!n)
		throw BaseException("the planet has no land within 60° of the equator to spawn on");
	return intToFloat(*n, BS);
}

bool terraSeam(engine::World &world, const v3f &nodes)
{
	const planet::Atlas *atlas = world.atlas ? &*world.atlas : nullptr;
	if (!atlas)
		return false;
	const std::optional<planet::Atlas::Node> from = atlas->charted(planet::Atlas::moverNode(nodes.X, nodes.Y, nodes.Z));
	return !from || !atlas->point(*from, nodes.X, nodes.Y, nodes.Z);
}

void terraOffSeam(engine::World &world, PlayerSAO *sao, const char *how)
{
	if (!world.atlas)
		return;
	// one sat in a machine goes where it does: it's carried over a seam by its root, and a
	// seat behind that can be a step past the new grid's edge (sprint 143: a pilot was sent
	// to the spawn mid-flight)
	if (sao->driving())
		return;
	const v3f pos = sao->getBasePosition() / BS;
	if (!terraSeam(world, pos))
		return;
	warningstream << "planet: " << sao->getPlayer()->getName() << " " << how << " in seam at " <<
			floatToInt(sao->getBasePosition(), BS) << ": moved to the spawn" << std::endl;
	sao->setPos(terraSpawn(world));
}

std::string terraTravel(engine::World &world, RemotePlayer *player, const std::string &id,
		std::optional<std::pair<double, double>> near)
{
	ServerTerra &t = *world.terra;
	PlayerSAO *sao = player->getPlayerSAO();
	if (!sao)
		return "not in the world";
	if (t.travelling.count(player->getName()))
		return "already on the way";
	if (!world.atlas)
		return "this world has no other bodies";
	const int body = terraBody(world, id);
	const std::vector<terragen::BodyWorld> &worlds = world.bodies;
	if (body < 0) {
		// every body at the home's scale: on a small world the others are too small to stand on
		if (worlds.size() == 1)
			return "no body called " + id + ": this world is too small for any other (a moon needs a planet 10k round or more)";
		std::string ids;
		for (const terragen::BodyWorld &w : worlds)
			ids += (ids.empty() ? "" : ", ") + w.id;
		return "no body called " + id + "; this world has: " + ids;
	}
	const std::string name = terraBodyName(world, body);
	const std::optional<v3s16> node = terraLanding(world, body, near);
	if (!node)
		return "no land on " + name + " within 30° of there";

	ServerTerra::Travel travel;
	travel.had = player->physics_override;
	travel.node = *node;
	travel.body = id;
	t.travelling[player->getName()] = travel;
	player->physics_override = held(player->physics_override);
	sao->m_physics_override_sent = false;
	return "";
}

std::string terraPlace(engine::World &world, RemotePlayer *player, v3s16 node)
{
	ServerTerra &t = *world.terra;
	PlayerSAO *sao = player->getPlayerSAO();
	if (!sao)
		return player->getName() + " isn't in the world yet";
	if (t.travelling.count(player->getName()))
		return player->getName() + " is already on the way somewhere";
	// (setPos does nothing to someone seated or held: said, not silently not done)
	if (sao->driving() || sao->isAttached())
		return player->getName() + " is in a seat: they need to get up first";
	if (terraSeam(world, intToFloat(node, 1)))
		return "there's no place there: it's between the planet's grids";
	ServerTerra::Travel travel;
	travel.had = player->physics_override;
	travel.node = node;
	t.travelling[player->getName()] = travel;
	player->physics_override = held(player->physics_override);
	sao->m_physics_override_sent = false;
	return "";
}

std::optional<s16> terraStand(engine::World &world, int body, s16 x, s16 z)
{
	const planet::Atlas *atlas = world.atlas ? &*world.atlas : nullptr;
	if (!atlas || !atlas->place({ x, 0, z }) || atlas->bodyAt({ x, 0, z }) != body)
		return std::nullopt;
	const TerraSurface s = terraSurface(world, v3s16(x, 0, z));
	return (s16)(std::max(s.ground, s.water.value_or(s.ground)) + 1);
}

std::optional<v3s16> terraGround(engine::World &world, int body, double lat, double lon)
{
	if (!world.atlas)
		return std::nullopt;
	const s16 level = world.emerge->getSpawnLevelAt(body, lat, lon);
	// over water, its surface
	const s32 layer = level < MAX_MAP_GENERATION_LIMIT ? level + 1 :
			world.emerge->mgparams->water_level + 1;
	return nodeAt(world, body, lat, lon, layer);
}

std::string terraBodyName(engine::World &world, int body)
{
	const std::vector<terragen::BodyWorld> &worlds = world.bodies;
	const terragen::System system(terragen::SystemSpec::forWorld(worlds.at(planet::Atlas::HOME).code.system()));
	return system.spec().bodies.at(worlds.at(body).system).name;
}

std::vector<std::string> terraBodyIds(engine::World &world)
{
	std::vector<std::string> ids;
	if (world.atlas)
		for (const terragen::BodyWorld &w : world.bodies)
			ids.push_back(w.id);
	return ids;
}

std::vector<RemotePlayer *> terraStepPlanet(engine::World &world, float dtime)
{
	std::vector<RemotePlayer *> arrived;
	// (placing someone is any world's; only a planet has seams to be taken off)
	const bool planet = world.atlas.has_value();
	ServerTerra &t = *world.terra;
	ServerMap &map = world.env->getServerMap();
	EmergeManager *emerge = world.emerge.get();
	std::unordered_set<std::string> here;
	for (RemotePlayer *player : world.env->getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || player->getPeerId() == PEER_ID_INEXISTENT)
			continue;
		const std::string &name = player->getName();
		here.insert(name);
		auto it = t.travelling.find(name);
		if (it == t.travelling.end()) {
			if (planet)
				terraOffSeam(world, sao, "was");
			continue;
		}
		ServerTerra::Travel &travel = it->second;
		if (travel.hold < 0) {
			// held on the screen while the land there is made, then put on it
			const v3s16 lo = getNodeBlockPos(travel.node - v3s16(REACH, REACH, REACH));
			const v3s16 hi = getNodeBlockPos(travel.node + v3s16(REACH, REACH, REACH));
			bool made = true;
			for (s16 x = lo.X; x <= hi.X; x++)
			for (s16 y = lo.Y; y <= hi.Y; y++)
			for (s16 z = lo.Z; z <= hi.Z; z++) {
				const v3s16 b(x, y, z);
				MapBlock *block = map.getBlockNoCreateNoEx(b);
				if (block && block->isGenerated())
					continue;
				made = false;
				if (!emerge->isBlockInQueue(b))
					emerge->enqueueBlockEmerge(PEER_ID_INEXISTENT, b, true);
			}
			if (!made)
				continue;
			sao->setPos(intToFloat(travel.node, BS));
			actionstream << "planet: " << name << (travel.body.empty() ? " placed" : " travelled to " + travel.body) <<
					" at " << travel.node << std::endl;
			travel.hold = HOLD;
			continue;
		}
		if ((travel.hold -= dtime) > 0)
			continue;
		player->physics_override = travel.had;
		sao->m_physics_override_sent = false;
		if (!travel.body.empty())
			arrived.push_back(player);
		t.travelling.erase(it);
	}
	for (auto it = t.travelling.begin(); it != t.travelling.end();)
		it = here.count(it->first) ? std::next(it) : t.travelling.erase(it);
	return arrived;
}
