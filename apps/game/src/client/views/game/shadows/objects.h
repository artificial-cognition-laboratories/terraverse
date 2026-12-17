// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <functional>
#include <vector>
#include <ISceneNode.h>
#include <IVideoDriver.h>
#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/client/views/game/shadows/layer.h"

enum E_SHADOW_MODE : u8
{
	ESM_RECEIVE = 0,
	ESM_BOTH,
};

struct NodeToApply
{
	NodeToApply(scene::ISceneNode *n,
			E_SHADOW_MODE m = E_SHADOW_MODE::ESM_BOTH) :
			node(n),
			shadowMode(m){};

	bool operator==(scene::ISceneNode *n) const { return node == n; }

	scene::ISceneNode *node;

	E_SHADOW_MODE shadowMode{E_SHADOW_MODE::ESM_BOTH};
	bool dirty{false};
};

// What isn't the map's blocks in the sun's shadow (sprints 160, 161): each listed node's whole tree drawn into the
// objects' map from the light (a figure is an empty root with its limbs and what it holds under it), each part reading
// the finished map, and what draws itself (the plants) asked to cast after them.
class ObjectShadows
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
	};
	explicit ObjectShadows(Opts o);

	// The depth shaders an object's drawn with: an animated mesh's skinned (none: the plain one), the rest's plain, and
	// its instanced twin for what draws itself
	struct Depth
	{
		video::E_MATERIAL_TYPE plain, skinned, instanced;
	};
	// A caster's frame: what's about `centre` (the scene, BS) out to `reach` (BS), drawn by `depth`
	struct Cast
	{
		v3f centre;
		float reach;
		video::E_MATERIAL_TYPE depth;
	};
	// What draws itself: it casts (choosing what's in the frame), and draws what it chose again by another material
	// type (the canopy's, from above). One: the plants (their view sets it, and clears it before it goes)
	struct Caster
	{
		std::function<void(const Cast &)> cast;
		std::function<void(video::E_MATERIAL_TYPE)> again;
	};
	void setCaster(Caster caster) { m_caster = std::move(caster); }

	// Each listed node's parts given the maps (those added later, as what's picked up, included)
	void receive(const std::vector<NodeToApply> &nodes, const shadows::Maps &maps);
	// Each casting node's visible parts, then the caster, drawn with the light's view and projection already set
	void cast(const std::vector<NodeToApply> &nodes, const Depth &depth, v3f centre, float reach);
	// What the caster chose in the last cast, drawn again by `type`
	void again(video::E_MATERIAL_TYPE type);

private:
	void castTree(scene::ISceneNode *node, const Depth &depth);

	video::IVideoDriver *m_driver;
	Caster m_caster;
};
