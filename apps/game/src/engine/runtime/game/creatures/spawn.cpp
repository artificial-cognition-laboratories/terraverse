// Terraverse: creatures filling the world (spawn.h).
#include "src/engine/runtime/game/creatures/spawn.h"
#include "src/engine/runtime/game/creatures/creatures.h"

#include "src/engine/engine.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/map/map.h"
#include <cmath>
#include <optional>
#include <vector>

namespace creatures {

namespace {

constexpr float EVERY = 2;          // s between looks
constexpr float NEAR = 64;          // m: what counts as about a player
constexpr size_t MOST = 10;         // creatures about a player, at most, before more come
constexpr float FROM = 20, TO = 44; // m: how far off they come (out of sight of where you look, mostly)
constexpr s16 UP = 20, DOWN = 30;   // nodes over and under the player searched for ground
constexpr u32 NIGHT = 350;          // of 1000, daylight under this is night: what comes out in the dark comes out
constexpr s16 UNDER = 6;            // nodes under the land's surface: a cave, dark whatever the hour
constexpr float PI_F = 3.14159265f;

// The top of the ground in a column, near `y`: a walkable node with room over it to stand. None if there's none in
// reach, or the map isn't there yet (or it's under water).
std::optional<v3s16> groundIn(Map &map, const NodeDefManager *ndef, s16 x, s16 z, s16 y);

} // namespace

Spawner::Spawner(Opts opts) : m_opts(opts), m_random(std::random_device()()) {}

void Spawner::step(float dt)
{
	m_for -= dt;
	if (m_for > 0 || m_opts.species.empty() || !m_on)
		return;
	m_for = EVERY;
	engine::World &world = m_opts.world;
	ServerEnvironment &env = *world.env;
	const NodeDefManager *ndef = world.nodes.get();
	for (RemotePlayer *player : env.getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || sao->isGone())
			continue;
		const v3f at = sao->getBasePosition();
		std::vector<ServerActiveObject *> about;
		env.getObjectsInsideRadius(about, at, NEAR * BS, [](ServerActiveObject *o) {
			return o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY && static_cast<EntitySAO *>(o)->getName() == KIND;
		});
		if (about.size() >= MOST)
			continue;

		const float angle = std::uniform_real_distribution<float>(0, 2 * PI_F)(m_random);
		const float far = std::uniform_real_distribution<float>(FROM, TO)(m_random);
		const v3s16 near = floatToInt(at, BS);
		const std::optional<v3s16> ground = groundIn(env.getMap(), ndef, near.X + s16(std::sin(angle) * far),
				near.Z + s16(std::cos(angle) * far), near.Y);
		if (!ground)
			continue;
		const v3s16 stand = *ground + v3s16(0, 1, 0);
		// dark: night, or well under the land's surface (a cave). (Not the map's light: the land is the client's to
		// make, sprint 145, and the server's copy isn't lit.)
		std::string biome;
		int surface = 0;
		try {
			biome = terraClimate(world, intToFloat(stand, 1)).biome; // (in nodes)
			surface = terraSurface(world, v3s16(stand.X, 0, stand.Z)).ground;
		} catch (const BaseException &) {
			continue; // (a seam: no place on a planet, so nothing lives there)
		}
		const bool dark = env.getDayNightRatio() < NIGHT || stand.Y < surface - UNDER;

		// what lives here: in the light, what its lands take; in the dark, what comes out in it
		std::vector<const std::pair<const std::string, Species> *> here;
		for (const auto &s : m_opts.species) {
			const Lives &l = s.second.lives;
			if (l.dark ? dark : !dark && l.biomes.count(biome))
				here.push_back(&s);
		}
		if (here.empty())
			continue;
		const auto &[name, species] = *here[std::uniform_int_distribution<size_t>(0, here.size() - 1)(m_random)];
		const int count = std::uniform_int_distribution<int>(species.lives.lo, species.lives.hi)(m_random);
		for (int i = 0; i < count; i++) {
			const v3f off(std::uniform_real_distribution<float>(-2, 2)(m_random), 0.2f, std::uniform_real_distribution<float>(-2, 2)(m_random));
			const float heading = std::uniform_real_distribution<float>(-PI_F, PI_F)(m_random);
			Creatures::hatch(env, {.species = name, .feet = intToFloat(stand, BS) + off * BS - v3f(0, 0.5f * BS, 0), .heading = heading, .origin = Origin::Wild});
		}
	}
}

namespace {

std::optional<v3s16> groundIn(Map &map, const NodeDefManager *ndef, s16 x, s16 z, s16 y)
{
	bool room = false; // two open nodes over this one
	int open = 0;
	for (s16 at = y + UP; at >= y - DOWN; at--) {
		bool valid = false;
		const MapNode n = map.getNode(v3s16(x, at, z), &valid);
		if (!valid || n.getContent() == CONTENT_IGNORE)
			return std::nullopt; // (not made yet)
		const ContentFeatures &f = ndef->get(n);
		if (f.liquid_type != LIQUID_NONE)
			return std::nullopt; // water: not here
		if (f.walkable) {
			if (room)
				return v3s16(x, at, z);
			open = 0;
		} else {
			open++;
		}
		room = open >= 2;
	}
	return std::nullopt;
}

} // namespace

} // namespace creatures
