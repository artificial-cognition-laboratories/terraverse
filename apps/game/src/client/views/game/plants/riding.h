// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/catalogue.h"
#include "library/universe/worlds/sim/flora/sprig/sprig.h"
#include <vector>

class ClientMap;
class NodeDefManager;
namespace video { class IVideoDriver; }

namespace plants {

/*
	Crowns carried by things that move (sprint 152: a felled tree falling): each
	frame, where each one's foot is now, drawn from the same meshes as the
	crowns standing in the map (Catalogue), lit where it is.
*/
class Riding
{
public:
	struct Opts
	{
		Catalogue &catalogue;
		const NodeDefManager *ndef;
	};
	explicit Riding(Opts o) : o(o) {}

	// A crown carried: its sprig, and its foot node's frame in the scene (BS, the scene's origin at the camera
	// offset): what its foot node's centre and axes are now.
	struct Carried
	{
		sprig::Sprig sprig;
		core::matrix4 foot;
	};
	// This frame's, with the map they're lit from, where the scene's origin is (nodes), and the camera (nodes).
	void update(std::vector<Carried> carried, ClientMap &map, v3s16 offset, v3f camera);
	void render(video::IVideoDriver *driver);

private:
	struct Drawn
	{
		Carried carried;
		video::SColor light;
		float away; // nodes from the camera
	};
	Opts o;
	std::vector<Drawn> m_drawn;
	static constexpr int LIGHT_UP = 12; // nodes up a crown its light's looked for (as a standing one's: place.cpp)
};

} // namespace plants
