// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/aim.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/views/game/plants/draw.h"
#include "src/client/views/game/plants/found.h"
#include "src/client/views/game/plants/riding.h"
#include "src/client/views/game/plants/thicket.h"
#include "src/client/views/game/plants/touch.h"
#include <ISceneNode.h>
#include <vector>

class ClientMap;
class NodeDefManager;
class ShadowRenderer;

namespace plants {

/*
	The plants drawn on their own (sprints 130, 131): the module's door.
	Every sprig the map blocks keep, a tree's crown (its leaves, twigs and
	flowers; its wood is the map's) or a small plant whole, found among the
	blocks the map draws (Found), bent where bodies touch them (Touch), and
	drawn at a detail its distance picks (Draw) from meshes every plant of
	an id shares (Catalogue). Never part of a map block's mesh: a forest
	doesn't make the map's meshes heavy, and a plant isn't culled with its
	foot's block.
*/
class View : public scene::ISceneNode
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
		IShaderSource *shaders;
		ITextureSource *textures;
		const NodeDefManager *ndef;
		float voxel_pixels; // the smallest a voxel's drawn on screen (as the ground's: detail::Sight)
		frame::Budget &budget; // the frame's time for what can wait (sprint 133)
		ShadowRenderer *shadows; // the crowns cast into its map while they're here (sprint 160); none: shadows off
		std::shared_ptr<const flora::Table> species; // the world's plant species (sprint 176)
		float leaf_gaps; // the share of a near plant's leaf voxels left out, to see through it (sprint 178)
	};
	explicit View(Opts o);
	~View();

	// A frame: the map, where the scene's origin is (the camera offset, nodes), the camera (nodes), how far the map's
	// drawn (nodes), the bodies about, and the crowns carried by things that move (sprint 152).
	void update(ClientMap &map, v3s16 offset, v3f camera, float range, const std::vector<Body> &bodies,
			std::vector<Riding::Carried> carried, float dtime);

	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

	// leaves, in the order they're built
	Catalogue catalogue;
	Found found;
	Touch touch;
	Draw draw;
	Riding riding;
	Aim aim; // the small plant looked at (sprint 171)
	Thicket thicket; // the bushes' middles, which push bodies out (sprint 171)

private:
	frame::Budget &m_budget; // (the catalogue's new meshes taken in by it)
	ShadowRenderer *m_shadows;
	struct Frame
	{
		ClientMap *map = nullptr;
		v3s16 offset;
		v3f camera;
		float range = 0, since_scan = 1e9f;
	} m_frame;
	aabb3f m_box{ v3f(-1e7f), v3f(1e7f) }; // they're wherever plants are: never culled as a whole
};

} // namespace plants
