// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/breaking/chips.h"
#include "src/client/world/breaking/looks.h"
#include <CMeshBuffer.h>
#include <ISceneNode.h>
#include <irr_ptr.h>

class ClientMap;

namespace breaking {

/*
	Breaking, as the client shows it (sprint 155): the module's door. The hits the server tells of thrown as
	chips (Chips), each the colour of the sixteenth it was (Looks), drawn as small tumbling cubes, lit by the
	light where they are. One mesh of them all, made again each frame: there are a few thousand at most.
*/
class View : public scene::ISceneNode
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
		ITextureSource *textures;
		const NodeDefManager *ndef;
	};
	explicit View(Opts o);

	// A frame: the hits told since the last, the map they fly in, where the scene's origin is (the camera
	// offset, nodes), the day's light.
	void update(const std::vector<Hit> &hits, ClientMap &map, v3s16 offset, u32 daynight, float dtime);
	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

	// leaves, in the order they're built
	Looks looks;
	Chips chips;

	static constexpr size_t MOST = 2000; // chips at once: a mesh of 16-bit indices holds 2700

private:
	// Whether the map's solid at a sixteenth: a walkable block, at a cell its shape (if it's cut) has.
	bool solid(v3s32 cell) const;
	// Every chip as a cube, lit where it is.
	void mesh(v3s16 offset, u32 daynight);

	const NodeDefManager *m_ndef;
	ClientMap *m_map = nullptr; // this frame's
	irr_ptr<scene::SMeshBuffer> m_buffer;
	aabb3f m_box{ v3f(-1e7f), v3f(1e7f) }; // wherever things are struck: never culled as a whole
};

} // namespace breaking
