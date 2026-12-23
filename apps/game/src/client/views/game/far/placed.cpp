// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/placed.h"
#include "src/client/views/game/far/tiles/held.h"
#include "src/client/views/game/far/tiles/boxes.h"
#include "src/client/views/game/sky/atlas_view.h"
#include "src/engine/build/make/surface/tiling.h"
#include <algorithm>
#include <unordered_map>
#include <ICameraSceneNode.h>
#include <SViewFrustum.h>

namespace far {

namespace {

bool culled(const scene::SViewFrustum &frustum, const v3f &centre, f32 radius);
// Whether a region's grid lies on the planet mirrored: its tiles' x, up and z a left-handed frame there, not as built
bool mirroredGrid(const Tiling &tiling, int face);
// Whether a placing turns a tile inside out
bool mirroredBy(const core::matrix4 &world);

} // namespace

std::vector<Placed> inSight(const Sight &sight)
{
	const std::vector<Drawn> &tiles = sight.tiles;
	const AtlasView &view = sight.view;
	const scene::ICameraSceneNode &camera = sight.camera;
	std::unordered_map<int, bool> mirrored; // by region: a few a frame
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
		if (tile.crowns && !tile.crowns->empty()) {
			if (first)
				local = tile.crowns_box;
			else
				local.addInternalBox(tile.crowns_box);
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
			aabb3f placed = local;
			world->transformBoxEx(placed);
			box.addInternalBox(placed);
		}
		const float reach = box.getExtent().getLength() / 2;
		if (culled(frustum, box.getCenter(), reach))
			continue;
		auto grid = mirrored.find(tile.key.face);
		if (grid == mirrored.end())
			grid = mirrored.emplace(tile.key.face, mirroredGrid(sight.tiling, tile.key.face)).first;
		const float centre = box.getCenter().getDistanceFrom(camera.getAbsolutePosition());
		out.push_back({ &tile, *world, centre - reach, centre + reach, grid->second != mirroredBy(*world),
			first ? aabb3f(v3f(0)) : local });
	}
	std::sort(out.begin(), out.end(), [](const Placed &a, const Placed &b) { return a.near < b.near; });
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

bool mirroredGrid(const Tiling &tiling, int face)
{
	const TileKey key{ 0, 0, 0, face };
	const Tiling::Vec o = tiling.point(key, 0, 0, 0), x = tiling.point(key, 1, 0, 0), y = tiling.point(key, 0, 1, 0),
			z = tiling.point(key, 0, 0, 1);
	const double ax = x.x - o.x, ay = x.y - o.y, az = x.z - o.z, bx = y.x - o.x, by = y.y - o.y, bz = y.z - o.z,
			cx = z.x - o.x, cy = z.y - o.y, cz = z.z - o.z;
	return ax * (by * cz - bz * cy) - ay * (bx * cz - bz * cx) + az * (bx * cy - by * cx) < 0;
}

bool mirroredBy(const core::matrix4 &m)
{
	const float det = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) + m[2] * (m[4] * m[9] - m[5] * m[8]);
	return det < 0;
}

} // namespace

} // namespace far
