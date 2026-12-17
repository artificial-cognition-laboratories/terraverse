// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/placed.h"
#include "src/client/views/game/far/tiles/held.h"
#include "src/client/views/game/far/tiles/boxes.h"
#include "src/client/views/game/sky/atlas_view.h"
#include <ICameraSceneNode.h>
#include <SViewFrustum.h>

namespace far {

namespace {

bool culled(const scene::SViewFrustum &frustum, const v3f &centre, f32 radius);

} // namespace

std::vector<Placed> inSight(const std::vector<Drawn> &tiles, const AtlasView &view, const scene::ICameraSceneNode &camera)
{
	// The camera's frustum as it draws this frame (its sides; the near and far planes aren't the far view's). Not
	// Camera::getFrustumCuller's, taken in update(): the node's frustum is made as it renders, so that was the last
	// frame's, against this frame's camera offset. Flying, as the offset stepped, it was a step off for a frame and
	// culled tiles in plain sight: holes, the neighbours' skirts standing round them.
	const scene::SViewFrustum &frustum = *camera.getViewFrustum();
	std::vector<Placed> out;
	out.reserve(tiles.size());
	for (const Drawn &tile : tiles) {
		const std::optional<core::matrix4> world = view.place(tile.middle);
		if (!world)
			continue;
		// (its parts' boxes joined, then placed once: each part's placed was a share of the frame, every tile)
		aabb3f local(v3f(0));
		bool first = true;
		if (tile.boxes) {
			local = tile.boxes->box(); // its land's (its parts are only its plants)
			first = false;
		}
		for (const auto &part : tile.parts) {
			if (first)
				local = part->getBoundingBox();
			else
				local.addInternalBox(part->getBoundingBox());
			first = false;
		}
		aabb3f box(world->getTranslation());
		if (!first) {
			world->transformBoxEx(local);
			box.addInternalBox(local);
		}
		const float reach = box.getExtent().getLength() / 2;
		if (culled(frustum, box.getCenter(), reach))
			continue;
		out.push_back({ &tile, *world, box.getCenter().getDistanceFrom(camera.getAbsolutePosition()) - reach });
	}
	return out;
}

namespace {

// Whether a ball's wholly outside the frustum's sides
bool culled(const scene::SViewFrustum &frustum, const v3f &centre, f32 radius)
{
	for (int p : { scene::SViewFrustum::VF_LEFT_PLANE, scene::SViewFrustum::VF_RIGHT_PLANE,
				 scene::SViewFrustum::VF_BOTTOM_PLANE, scene::SViewFrustum::VF_TOP_PLANE })
		if (frustum.planes[p].getDistanceTo(centre) > radius)
			return true;
	return false;
}

} // namespace

} // namespace far
