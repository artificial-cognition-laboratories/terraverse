// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/plants/catalogue.h"
#include "library/universe/worlds/gen/flora/floragen/bend/bend.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <SMaterial.h>
#include <memory>
#include <string>
#include <vector>

namespace video { class IVideoDriver; class ITexture; }

namespace plants {

/*
	One plant being bent (sprint 130): its springs (flora::bend) and its
	bones' poses, which move its shared mesh on the GPU (ShaderFeatures::
	plant_bones): a texture of them, written only when its pose moved. Made
	when a body first brushes it, let go once it's back at rest and nothing's
	in reach of it. (Moved on the CPU, each frame, from RAM, a jungle's dozens
	round a walker held the frame at 20 fps: sprint 131.)
*/
class Bent
{
public:
	// `name`: its poses' texture's, the driver's own (textures are found by name)
	Bent(Catalogue::Held held, video::IVideoDriver *driver, const std::string &name);

	// The main thread's, the job idle: the bodies in its own space (blocks from its foot's floor) for the next step
	void feel(std::vector<flora::bend::Body> bodies) { m_bodies = std::move(bodies); }
	// Touch's job's: `dt` s on, pushed by what it felt
	void step(float dt);
	// The main thread's, the job idle: whether the last step left it at rest; its poses taken to be drawn
	bool resting() const { return m_resting; }
	void collect();
	bool near(const flora::bend::Body &body) const { return m_bend.near(body); }
	// Drawn as its shared mesh would be (the world transform set), with `material` (Catalogue::bent, lit and wound).
	void draw(video::IVideoDriver *driver, video::SMaterial material);
	const Catalogue::Made &made() const { return *m_held.made; }

private:
	Catalogue::Held m_held; // first: the bend reads its bones
	flora::bend::Bend m_bend;
	std::shared_ptr<video::ITexture> m_poses; // three texels a bone, a row each (removed from the driver with it)
	std::vector<flora::bend::Body> m_bodies; // what pushes it (feel)
	std::vector<float> m_texels;  // its poses as collected, to be written to its texture
	bool m_moved = false;   // its pose moved since it was collected (the job's)
	bool m_upload = true;   // collected since its texture was written (the main thread's)
	bool m_resting = false; // as the last step left it
	void pack();
};

} // namespace plants
