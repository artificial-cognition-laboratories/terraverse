// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/render/effects/draw.h"
#include "src/engine/runtime/game/effects/wire.h"
#include "library/platform/base/irr_aabb3d.h"
#include "library/render/effects/effects.h"
#include <ISceneNode.h>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class ClientEnvironment;
class ClientMap;
class IShaderSource;
class NodeDefManager;
class EffectLightUniforms;

namespace effects_view {

/*
	Effects in the world, as the client plays them (sprint 183): what the server tells (TOCLIENT_EFFECT), played by
	library/render/effects from each definition and seed, stepped each frame against the map's walkable blocks, and
	drawn by EffectsDraw after the solid world. An effect the server moves is carried on at its velocity between
	its moves. The library works a half node over from the map, so that a node is a whole cell of it.

	Main thread.
*/
class View : public scene::ISceneNode
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
		IShaderSource *shaders;
		const NodeDefManager *ndef;
		ClientEnvironment &env; // the objects effects are held by
		EffectLightUniforms &lights; // what the effects light the world by, set each frame
	};
	explicit View(Opts o);

	// A frame: what's been told since the last, the map they fly in, the scene's origin (camera offset, nodes).
	// The eye's at `eye` (nodes): the lights nearest it are what's lit.
	void update(std::vector<effects_wire::Message> told, ClientMap &map, v3s16 offset, v3f eye, float dtime);
	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

private:
	void take(const effects_wire::Message &m);

	// One the server's playing, carried on between its moves
	struct Moving
	{
		effects::Id id;
		v3f at, dir, velocity;
		uint16_t object = 0; // held by it: `at` its offset in the object's axes
	};
	// Where one held by an object is now (nodes); none once the object's gone.
	std::optional<v3f> held(const Moving &mv) const;

	const NodeDefManager *m_ndef;
	ClientEnvironment &m_env;
	EffectLightUniforms &m_lights;
	effects::Effects m_fx;
	EffectsDraw m_draw;
	std::unordered_map<std::string, effects::Def> m_defs;
	std::unordered_map<uint32_t, Moving> m_moving;
	v3s16 m_offset;
	aabb3f m_box{ v3f(-1e7f), v3f(1e7f) }; // wherever they're played: never culled as a whole
};

} // namespace effects_view
