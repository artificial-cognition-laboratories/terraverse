// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/damage/dealt.h"
#include "library/platform/base/irr_aabb3d.h"
#include <ISceneNode.h>
#include <random>
#include <vector>

/*
	Damage numbers (sprint 191): what this player's blows took, popping off where each landed, drifting up and
	fading. White for a body, a headshot gold and bigger, a killing blow bigger still, in the game's blocky digits, sized as if they stood where the blow landed. Blows that land together
	close by (a shotgun's pellets) are one number, their sum. Drawn over the world, after it (ESNRP_GUI), in the
	game's own drawing; nothing here is a mod's.

	The main thread.
*/
namespace arms {

class Numbers : public scene::ISceneNode
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
	};
	explicit Numbers(Opts o);

	// What came since the last frame, the camera's offset (nodes) the scene is drawn about.
	void update(std::vector<damage::Dealt> dealt, v3s16 offset, float dtime);

	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

private:
	struct Shown
	{
		damage::Dealt dealt;
		v3f drift;   // nodes it goes over its life, up and a little aside
		float age = 0;
	};
	std::vector<Shown> m_shown;
	v3s16 m_offset;
	std::mt19937 m_random{ 191 };
	aabb3f m_box{ v3f(-1e9f), v3f(1e9f) };
};

} // namespace arms
