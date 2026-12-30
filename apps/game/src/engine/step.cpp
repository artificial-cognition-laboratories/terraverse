// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A world's step (.agents/planning/arc-testing.md, phase 2): what Server::AsyncRunStep did of the world, in
// the order it did it. What players are told of it is the host's, after (World::Stepped).
#include "src/engine/engine.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/sim/ground/ground.h"
#include "src/engine/platform/system/profiler.h"
#include "src/engine/runtime/game/arms/arms.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/effects/auras.h"
#include "src/engine/runtime/game/fell/fell.h"
#include "src/engine/runtime/game/magic/magic.h"
#include "src/engine/runtime/sim/edge/edge.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/servermap.h"
#include "library/platform/trace/trace.h"
#include "library/universe/worlds/gen/terra/planet/src/pager.h"

namespace engine {

namespace {

void pressGround(World &world, float dtime);
void keepPlanetWindow(World &world);

} // namespace

World::Stepped World::step(float dtime)
{
	Stepped stepped;
	{
		std::lock_guard<std::mutex> held(lock);
		uptime += dtime;
		// machines move by physics, then the environment steps (sprint 57)
		if (machines)
			{ TF_ZONE("World: machines"); machines->step(dtime); }
		// what that pressed into loose ground, and how it slides (sprint 84); none where the ground's whole blocks
		if (piles && ground::SLUMPS)
			pressGround(*this, dtime);
		{ TF_ZONE("World: environment"); env->step(dtime); }

		// each body's weight, from the planet's pull at its height
		{ TF_ZONE("World: gravity"); terraStepGravity(*this); }
		if (terra->creatures) { TF_ZONE("World: creatures"); terra->creatures->spawner.step(dtime); } // the wild, about players (sprint 182)
		if (terra->edge) { TF_ZONE("World: edge"); terra->edge->step(); } // fallen off a disc or a cube (sprint 188)
		if (terra->arms) { TF_ZONE("World: arms"); terra->arms->guns.step(); terra->arms->bullets.step(dtime); terra->arms->spouts.step(dtime); } // reloads done, ammunition shown (sprint 154); drops flying (189)
		if (terra->melee) { TF_ZONE("World: melee"); terra->melee->step(); } // guards raised (sprint 208)
		if (terra->magic) { TF_ZONE("World: magic"); terra->magic->step(dtime); } // bolts flying (sprint 184)
		if (terra->auras) { TF_ZONE("World: auras"); terra->auras->step(); } // what's held, worn (sprint 184)
		{ TF_ZONE("World: matter"); stepped.matter = terraStepMatter(*this, dtime); }
		// the shore's smoothed ground holds water as a fill (sprint 81)
		terraFillShore(*this, shore.take());

		// the rivers round each player, as the weather fills them (sprint 115)
		if ((m_clocks.rivers -= dtime) <= 0) {
			m_clocks.rivers = 2;
			stepped.rivers = terraStepRivers(*this);
		}
		// dammed rivers' lakes rise (sprint 115)
		m_clocks.lakes += dtime;
		if (m_clocks.lakes >= 0.5f) {
			{ TF_ZONE("World: lakes"); terraStepLakes(*this, m_clocks.lakes); }
			m_clocks.lakes = 0;
		}
		// the planet's window follows the players: often, as a flight's lead (Pager::LEAD) is only as good as
		// how soon it's seen
		if (pager && (m_clocks.window -= dtime) <= 0) {
			m_clocks.window = 0.25f;
			keepPlanetWindow(*this);
		}

		// the map's timers, and what's gone unused unloaded
		constexpr float UNLOAD_EVERY = 2.95f;
		ServerMap &map = env->getServerMap();
		if (m_clocks.unload.step(dtime, UNLOAD_EVERY)) {
			ScopeProfiler sp(g_profiler, "World: map timer and unload");
			map.timerUpdate(UNLOAD_EVERY, std::max(settings.keeping.unload_after, 0.f), -1);
		}
		// (orphan MapBlock pointers dangle after this)
		map.step();
	}

	// liquids flow
	m_clocks.liquids += dtime;
	if (m_clocks.liquids >= settings.keeping.liquids_every) {
		m_clocks.liquids -= settings.keeping.liquids_every;
		std::lock_guard<std::mutex> held(lock);
		ScopeProfiler sp(g_profiler, "World: liquid transform");
		std::map<v3s16, MapBlock *> modified;
		env->getServerMap().transformLiquids(modified, env.get());
		if (!modified.empty()) {
			MapEditEvent event;
			event.type = MEET_OTHER;
			event.low_priority = true;
			event.setModifiedBlocks(modified);
			env->getMap().dispatchEvent(event);
		}
	}
	return stepped;
}

namespace {

// Wheels and feet pressing into loose ground, and the ground sliding.
void pressGround(World &world, float dtime)
{
	constexpr float FOOT = 0.12f;      // nodes: a sole's patch, as a circle
	constexpr float PERSON = 800.f;    // N
	constexpr float PI = 3.14159265f;
	if (pile::WHEELS_PRESS && world.machines)
		for (const workshop::Motion::WheelOn &w : world.machines->motion().wheelsOn()) {
			const float r = w.contact.width / 2;
			const v3f at(w.contact.at.X, w.contact.at.Y, w.contact.at.Z);
			world.piles->press((u64(w.object) << 8) | w.contact.wheel, at, r, w.contact.load / (PI * r * r) / 1000);
		}
	for (RemotePlayer *player : pile::FEET_PRESS ? world.env->getPlayers() : std::vector<RemotePlayer *>()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao || sao->isGone() || sao->getParent() || sao->driving()) // (sat, their feet aren't on it)
			continue;
		world.piles->press((u64(1) << 40) | sao->getId(), sao->getBasePosition() / BS, FOOT,
				PERSON / (PI * FOOT * FOOT) / 1000);
	}
	world.piles->step(dtime);
	g_profiler->avg("World: piles awake", world.piles->awake());
}

// The tiles each player stands in (and is going to) kept in the planet's window.
void keepPlanetWindow(World &world)
{
	std::vector<planet::Pager::Point> points;
	for (RemotePlayer *player : world.env->getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao)
			continue;
		const v3f p = sao->getBasePosition() / BS;
		const planet::Atlas::Node n = planet::Atlas::moverNode(p.X, p.Y, p.Z);
		// above the sky, the column under them, as their mover charts it: flying high
		// kept nothing, and the next tile never came
		const std::optional<planet::Atlas::Node> under = world.atlas->charted(n);
		const std::optional<planet::Atlas::Cell> c = under ? world.atlas->cell(*under) : std::nullopt;
		if (!c) {
			// in the seam: a mover held past its tile's edge till the next tile comes. Kept
			// where it last was (Pager::Point): skipped, the tile it waited for never came
			points.push_back({ player->getName(), std::nullopt });
			continue;
		}
		// where they are, not their column's top: high up, the columns lean off the
		// ground under them, and that's what their mover steps into (Atlas::carry)
		points.push_back({ player->getName(),
				planet::Pager::Where{ c->body, *world.atlas->point(*under, p.X, p.Y + planet::Atlas::UP, p.Z) } });
		// where they are on which body, for when they're back (emergePlayer)
		sao->getMeta().setString("planet_cell", world.bodies.at(c->body).id + " " +
				std::to_string(world.atlas->regionNumber(c->body, c->region, c->index)) + " " +
				std::to_string(c->i) + " " + std::to_string(c->j) + " " + std::to_string(c->k) + " " +
				std::to_string(p.X - n.x) + " " + std::to_string(p.Y - n.y) + " " + std::to_string(p.Z - n.z));
	}
	world.pager->keep(points, world.uptime);
}

} // namespace

} // namespace engine
