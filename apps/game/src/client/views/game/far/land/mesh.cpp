// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/land/mesh.h"
#include "src/engine/build/make/surface/tiling.h"
#include "src/client/views/game/far/land/faces.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/map/light/light.h"
#include <algorithm>
#include <limits>
#include <cmath>

namespace far {

using namespace faces;

namespace {

// How far a tile's skirt hangs below its edge cells' ground, in its cells.
static constexpr s32 SKIRT = 2;
// How far, in its cells, a cell reaches into a seam beside it.
static constexpr float REACH = 0.5f;

// A block at y fills y − ½ .. y + ½: water's, a trunk's and a canopy's faces are at its top
static float top(s32 y)
{
	return (float)y + 0.5f;
}

// The ground's faces are at its block's middle: where the near world's smoothed ground
// stands on average (its field runs through the block's corners, a slope's surface
// half a block under its top blocks'). At the block's top the far land stood up to a
// block over the near ground where the two met, a ledge along every crest past the
// near world's edge.
static float ground(s32 y)
{
	return (float)y;
}

// Full sunlight on the engine's light curve. (The curve is the client's:
// set_light_curve. Unset, every level is 0.)
static float sunLight()
{
	const float sun = (float)decode_light(LIGHT_SUN);
	if (sun == 0)
		throw BaseException("far mesh: the light curve isn't set (set_light_curve)");
	return sun;
}
// Under water, light falls a level per block of it (water passes light,
// not sunlight). At height y (a face's edge) under a surface at `water`.
static float lightAt(float y, s32 water)
{
	const float sun = sunLight();
	s32 depth = (s32)std::ceil((float)water + 0.5f - y);
	return (float)decode_light((u8)std::clamp(LIGHT_SUN - depth, 0, (int)LIGHT_SUN)) / sun;
}

} // namespace

/*
	A step's topsoil, as the near ground draws it (content_mapblock: drawGround's
	risers): a step `rise` blocks high per block across stands for a sixteenth's
	steps, each showing the top of its side's texture, that share of a block high.
	A gentle slope's are the top of a grass side, its green; a steep one's go down
	into its dirt. Drawn in the side's colour, every step of the far land's gentle
	slopes was a brown stripe, where the near ground's were green.
*/
video::SColorf topsoil(const Palette &palette, MapNode top, Face face, float rise)
{
	// a sixteenth's step is rise / 16 blocks. To two sixteenths it's drawn with the
	// top's texture near (content_mapblock: GENTLE_RISE), so here the top's colour;
	// steeper, the side's texture from its top, all of the side's colour by half a
	// block (eight in one: a cliff)
	const float shown = std::clamp((rise / 16.f - 2.f / 16.f) / (0.5f - 2.f / 16.f), 0.f, 1.f);
	const video::SColorf up = palette.face(top, UP), side = palette.face(top, face);
	return video::SColorf(up.r + (side.r - up.r) * shown, up.g + (side.g - up.g) * shown,
			up.b + (side.b - up.b) * shown, 1);
}

video::SColorf surface(const Cell &cell, const Palette &palette)
{
	video::SColorf ground = palette.face(cell.top, UP);
	// (the plants on it, its undergrowth and the crowns over it, are the shaders', painted a block at a time:
	// paintedPlants)
	if (cell.water <= cell.ground)
		return ground;
	// the liquid, seen through as the near world's is
	return under(palette, cell.liquid, ground, cell.water - cell.ground);
}

video::SColorf under(const Palette &palette, MapNode liquid, video::SColorf floor, s32 depth)
{
	return palette.through(liquid, floor, lightAt(top(0), depth));
}

Mesh mesh(const Tile &tile, const Palette &palette)
{
	Builder b;
	const s32 cell = tile.key.cell();
	static const s32 DI[4] = { 1, -1, 0, 0 }, DJ[4] = { 0, 0, 1, -1 };
	static const Face SIDE[4] = { EAST, WEST, NORTH, SOUTH };
	sunLight(); // tiles are lit by it: unset, say so whatever the tile
	// A row's tops alike side by side (as high, as coloured, as sloped: a
	// sea's, a plain's) as one face: cell by cell, a planet's worth of them
	// was most of what the Planetarium sent the GPU each frame (sprint 114)
	struct Tops
	{
		bool open = false;
		std::vector<float> xs; // its cells' edges
		float z0 = 0, z1 = 0, y = 0;
		video::SColorf colour;
		v3f normal;
		u8 quarter = 0;
	} run;
	const auto flush = [&] {
		if (!run.open)
			return;
		const u8 was = b.quarter;
		b.quarter = run.quarter;
		b.row(run.xs, run.z0, run.z1, run.y, run.colour, run.normal);
		b.quarter = was;
		run.open = false;
	};
	for (s32 j = 0; j < TILE; j++) {
		const float cz0 = (float)(j * cell) - 0.5f, cz1 = cz0 + (float)cell;
		flush();
		// this cell's top: onto the run if it carries it on, else a run of its own
		const auto topFace = [&](float x0, float x1, float z0, float z1, float y, video::SColorf colour, v3f normal) {
			const video::SColorf &r = run.colour;
			if (run.open && run.quarter == b.quarter && run.xs.back() == x0 && run.z0 == z0 && run.z1 == z1 && run.y == y &&
					r.r == colour.r && r.g == colour.g && r.b == colour.b && run.normal == normal) {
				run.xs.push_back(x1);
				return;
			}
			flush();
			run.open = true;
			run.xs.assign({ x0, x1 });
			run.z0 = z0;
			run.z1 = z1;
			run.y = y;
			run.colour = colour;
			run.normal = normal;
			run.quarter = b.quarter;
		};
		for (s32 i = 0; i < TILE; i++) {
			const Cell &c = tile.at(i, j);
			if (c.space)
				continue;
			b.quarter = (u8)((i >= TILE / 2) | (j >= TILE / 2) << 1);
			const float cx0 = (float)(i * cell) - 0.5f, cx1 = cx0 + (float)cell;
			const bool wet = c.water > c.ground;
			// A cell beside one the atlas has none of reaches half a cell into
			// it: a coarse cell is no cell when its middle isn't, though up to
			// half of it is, and the region across the seam stops the same way;
			// between them the background showed (TestFar testNoHolesFromAbove).
			const float reach = REACH * cell;
			const float x0 = tile.at(i - 1, j).space ? cx0 - reach : cx0, x1 = tile.at(i + 1, j).space ? cx1 + reach : cx1;
			const float z0 = tile.at(i, j - 1).space ? cz0 - reach : cz0, z1 = tile.at(i, j + 1).space ? cz1 + reach : cz1;
			if (!wet) {
				// its top faces the way the land slopes across it, so a view that
				// shades relief (the Planetarium's) can; the far view's shader
				// doesn't read normals
				const auto height = [&](s32 di, s32 dj) {
					const Cell &n = tile.at(i + di, j + dj);
					return (float)(n.space ? c.ground : n.ground);
				};
				const float gx = (height(1, 0) - height(-1, 0)) / (2.0f * cell), gz = (height(0, 1) - height(0, -1)) / (2.0f * cell);
				topFace(x0, x1, z0, z1, ground(c.ground), surface(c, palette), v3f(-gx, 1, -gz).normalize());
			} else {
				topFace(x0, x1, z0, z1, top(c.water), surface(c, palette), v3f());
			}

			for (int k = 0; k < 4; k++) {
				const s32 ni = i + DI[k], nj = j + DJ[k];
				Cell n = tile.at(ni, nj);
				// below this the wall is skirt, not land: the neighbour's own ground
				// (toward a seam, all of it)
				const float real = n.space ? std::numeric_limits<float>::infinity() : ground(n.ground);
				const bool within = !n.space && ni >= 0 && ni < TILE && nj >= 0 && nj < TILE;
				// at the tile's edge, a skirt: the next tile may be coarser or finer,
				// its edge not meeting ours vertex for vertex; a wall hung below the
				// ground fills what would show through. Toward a seam too, from
				// where the cell reaches: the region across it may stand lower.
				if (n.space) {
					n.ground = c.ground - SKIRT * cell;
					n.water = std::max(n.ground, c.water) - SKIRT * cell;
				} else if (ni < 0 || ni >= TILE || nj < 0 || nj >= TILE) {
					n.ground = std::min(n.ground, c.ground - SKIRT * cell);
					n.water = std::min(n.water, std::max(n.ground, c.water) - SKIRT * cell);
				}
				Face face = SIDE[k];
				// a cliff: the soil's bands, then rock. Not one all under the
				// water beside it: its top is drawn opaque over it (the far
				// view's and the Planetarium's), and a sea floor's every step
				// went to the GPU unseen (sprint 114)
				if (n.ground < c.ground && !(within && n.water > n.ground && n.water >= c.ground)) {
					float low = ground(n.ground), high = ground(c.ground);
					float bands[3] = { ground(c.top_end), ground(c.filler_end), low };
					MapNode nodes[3] = { c.top, c.filler, c.rock };
					float upper = high;
					// a step under water is lit as deep as it is: the neighbour's
					// water is what lies against it
					bool under = n.water > n.ground;
					for (int band = 0; band < 3 && upper > low; band++) {
						float lower = std::max(bands[band], low);
						// the part of it over the neighbour's ground is land; under, skirt
						const float cut = std::clamp(real, lower, upper);
						for (int part = 0; part < 2; part++) {
							const float y0 = part ? lower : cut, y1 = part ? cut : upper;
							b.skirt = part == 1;
							b.side(x0, x1, z0, z1, y0, y1, face,
									band == 0 ? topsoil(palette, nodes[0], face, (float)(c.ground - n.ground) / cell)
											: palette.face(nodes[band], face),
									under ? lightAt(y0, n.water) : 1.0f, under ? lightAt(y1, n.water) : 1.0f);
						}
						b.skirt = false;
						upper = std::min(upper, lower);
					}
				}
				// a liquid's edge, where the land beyond is lower than its surface
				if (wet) {
					// (a dry neighbour's water is its ground: its face is the ground's, half a block under)
					float beyond = n.water > n.ground ? std::max(ground(n.ground), top(n.water)) : ground(n.ground);
					b.side(x0, x1, z0, z1, std::max(beyond, ground(c.ground)), top(c.water), face,
							palette.face(c.liquid, face));
				}
			}


		}
	}
	flush(); // (the last row's)
	plants(b, tile, palette, faces::Shading::Baked);
	return std::move(b.mesh);
}

Mesh plantMesh(const Tile &tile, const Palette &palette)
{
	Builder b;
	plants(b, tile, palette, faces::Shading::Shader);
	return std::move(b.mesh);
}

void place(const Tiling &tiling, Mesh &mesh, const TileKey &key)
{
	const Tiling::Vec mid = tiling.middle(key);
	const float half = key.span() / 2.0f - 0.5f;
	// the tile's own axes at its middle, for the normals
	const auto axis = [&](double dx, double dy, double dz) {
		const Tiling::Vec a = tiling.point(key, half + dx, -0.5 + dy, half + dz), b = tiling.point(key, half - dx, -0.5 - dy, half - dz);
		return v3f(a.x - b.x, a.y - b.y, a.z - b.z).normalize();
	};
	const v3f ex = axis(0.5, 0, 0), ez = axis(0, 0, 0.5);
	for (Mesh::Part &part : mesh.parts)
		for (Vertex &v : part.vertices) {
			const v3f t = v.Pos / BS;
			const Tiling::Vec p = tiling.point(key, t.X, t.Y, t.Z);
			v.Pos = v3f(p.x - mid.x, p.y - mid.y, p.z - mid.z) * BS;
			// up is the planet's at the vertex, not the tile's middle: else a
			// flat top leans more toward the tile's edge, and shading by the
			// normal draws every tile's outline (east and north kept square to it)
			const v3f up = v3f(p.x, p.y, p.z).normalize();
			const v3f east = (ex - up * ex.dotProduct(up)).normalize();
			const v3f north = up.crossProduct(east) * (up.crossProduct(east).dotProduct(ez) < 0 ? -1.f : 1.f);
			v.Normal = (east * v.Normal.X + up * v.Normal.Y + north * v.Normal.Z).normalize();
		}
}


} // namespace far
