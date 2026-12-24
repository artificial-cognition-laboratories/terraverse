#include "src/server/runtime/mods/modapi/effects.h"

#include "src/server/server.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/server/runtime/mods/modapi/blocks.h"
#include <cmath>

namespace modapi {

Effects::Effects(Opts o) :
	m_server(o.server),
	m_blocks(o.blocks)
{}

sidecar::Entries Effects::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [world, name, x, y, z, dx, dy, dz, body] → id
		{ Call::EffectPlay, [this](const Args &a) {
			effects_played::Played *played = m_server.terra().effects.get();
			if (!played)
				throw Refusal("NOT_WIRED", "no effects run on this server");
			const std::string name = a.string(1);
			if (!played->has(name))
				throw Refusal("ARGUMENT_INVALID", name + " isn't an effect any mod declared (content.effects)");
			const v3f at((f32)a.number(2), (f32)a.number(3), (f32)a.number(4));
			const u16 body = (u16)a.integer(8);
			if (!body) // (one a body holds goes where it is, on its world)
				m_blocks.on(a.string(0), v3s16((s16)std::floor(at.X + 0.5f), (s16)std::floor(at.Y + 0.5f), (s16)std::floor(at.Z + 0.5f)));
			v3f dir((f32)a.number(5), (f32)a.number(6), (f32)a.number(7));
			if (dir.getLengthSQ() < 1e-6f)
				dir = v3f(0, 1, 0);
			const uint32_t id = played->play({ .name = name, .at = at, .dir = dir.normalize(), .object = body });
			m_playing.insert(id);
			return answers::number(id);
		} },
		// [id]
		{ Call::EffectStop, [this](const Args &a) {
			const uint32_t id = (uint32_t)a.integer(0);
			if (effects_played::Played *played = m_server.terra().effects.get(); played && m_playing.erase(id))
				played->stop(id);
			return answers::none();
		} },
	};
}

void Effects::reset()
{
	if (effects_played::Played *played = m_server.terra().effects.get())
		for (const uint32_t id : m_playing)
			played->stop(id);
	m_playing.clear();
}

} // namespace modapi
