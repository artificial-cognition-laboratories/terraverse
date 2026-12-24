// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/mesh.h"
#include "src/engine/platform/base/constants.h"

namespace far::faces {

// A plant's vertices' alpha (far_globe_shader): not a skirt's 0 nor the land's 255. The shader drops a plant in any
// column the near world has (its mask), however high: the near world draws its own plants there, and the air over
// its ground isn't in its blocks.
inline constexpr u8 PLANT_ALPHA = 192;

inline const v3f NORMAL[6] = { { 0, 1, 0 }, { 0, -1, 0 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };


// A tile's blocks of cells, BLOCK × BLOCK each (Boxes::BLOCK): its parts are each one block's, so a far tile's crowns
// are drawn and tested against the depth a block at a time (batch/seen.h), and a quarter's are its four
constexpr s32 BLOCK = 8, BLOCKS = TILE / BLOCK;
constexpr u8 blockOf(s32 i, s32 j) { return (u8)((j / BLOCK) * BLOCKS + i / BLOCK); }
constexpr u8 quarterOf(u8 block) { return (u8)((block % BLOCKS >= BLOCKS / 2) | (block / BLOCKS >= BLOCKS / 2) << 1); }

// Collects quads into parts of at most 65536 vertices, one block's each.
class Builder
{
public:
	Mesh mesh;
	u8 block = 0; // the block the cell being built lies in (blockOf)
	bool plant = false; // what's built now is a plant's: the near world's own plants stand where it has columns
	bool skirt = false; // what's built now hangs below the ground to fill a crack
	// the cell what's built now stands on (j · TILE + i), −1 none: a plant's, so a smooth tile stands it on its own
	// ground, not its cell's rounded top (far_globe_shader; its vertices' first texture coords' y)
	s32 cell_at = -1;
	// a plant's: its cell's ground's top, as its corners' y (blocks). Its vertices carry their height over it (first
	// texture coords' x) and where they are on the tile's grid (second, blocks from its corner), so the shader marches
	// its sun through the tile's crowns (far_globe_shader: crownShadow)
	float plant_floor = 0;

	// a quad from four corners (in blocks), wound to face `face`. A skirt's
	// carry alpha 0 (skirt, below): the far view draws them only behind the
	// land, where a crack or a tile not built yet shows through.
	void quad(const v3f (&corner)[4], Face face, video::SColorf colour)
	{
		quad(corner, face, { 1, 1, 1, 1 }, colour);
	}

	// with each corner lit to its own level (0..1), as smooth lighting does
	void quad(const v3f (&corner)[4], Face face, const float (&lit)[4], video::SColorf colour, v3f normal = {})
	{
		if (normal == v3f())
			normal = NORMAL[face];
		const v3f normals[4] = { normal, normal, normal, normal };
		quad(corner, lit, colour, normals);
	}

	// each corner its own way (a far crown's, rounded: plant_faces.cpp)
	void quad(const v3f (&corner)[4], const float (&lit)[4], video::SColorf colour, const v3f (&normals)[4])
	{
		int &at = m_last[block];
		if (at < 0 || mesh.parts[at].vertices.size() + 4 > 65536)
			at = started();
		Mesh::Part &p = mesh.parts[at];
		u16 base = p.vertices.size();
		for (int k = 0; k < 4; k++) {
			// (no shade by the way it faces: the shader lights it by its normal, lighting.glsl)
			video::SColor c = video::SColorf(colour.r * lit[k], colour.g * lit[k], colour.b * lit[k], 1).toSColor();
			c.setAlpha(skirt ? 0 : plant ? PLANT_ALPHA : 255);
			if (plant)
				p.vertices.emplace_back(corner[k] * BS, normals[k], c, v2f(corner[k].Y - plant_floor, (f32)cell_at),
						v2f(corner[k].X + 0.5f, corner[k].Z + 0.5f));
			else
				p.vertices.emplace_back(corner[k] * BS, normals[k], c, v2f(0, (f32)cell_at), v2f(0, 0));
		}
		p.indices.insert(p.indices.end(), { base, (u16)(base + 1), (u16)(base + 2), base, (u16)(base + 2), (u16)(base + 3) });
	}

	// the horizontal face at height y over [x0, x1] × [z0, z1]
	// `normal`: the land's way up where it slopes (none: the face's own)
	void flat(float x0, float x1, float z0, float z1, float y, Face face, video::SColorf colour, v3f normal = {})
	{
		static const float LIT[4] = { 1, 1, 1, 1 };
		if (face == UP)
			quad({ { x0, y, z0 }, { x0, y, z1 }, { x1, y, z1 }, { x1, y, z0 } }, face, LIT, colour, normal);
		else
			quad({ { x0, y, z0 }, { x1, y, z0 }, { x1, y, z1 }, { x0, y, z1 } }, face, colour);
	}

	// tops at height y over [xs[0], xs[n]] × [z0, z1], alike (colour, normal),
	// as one strip: a vertex pair at every cell's edge, shared, so the strip
	// bends onto the planet as its neighbours do (one long quad, bent only at
	// its ends, left cracks against the next row's)
	void row(const std::vector<float> &xs, float z0, float z1, float y, video::SColorf colour, v3f normal)
	{
		if (normal == v3f())
			normal = NORMAL[UP];
		const size_t n = xs.size();
		int &at = m_last[block];
		if (at < 0 || mesh.parts[at].vertices.size() + 2 * n > 65536)
			at = started();
		Mesh::Part &p = mesh.parts[at];
		const u16 base = p.vertices.size();
		const video::SColor c = video::SColorf(colour.r, colour.g, colour.b, 1).toSColor();
		for (float x : xs) {
			p.vertices.emplace_back(v3f(x, y, z0) * BS, normal, c, v2f(0, (f32)cell_at), v2f(0, 0));
			p.vertices.emplace_back(v3f(x, y, z1) * BS, normal, c, v2f(0, (f32)cell_at), v2f(0, 0));
		}
		// as flat()'s UP quad winds: (x0, z0), (x0, z1), (x1, z1), (x1, z0)
		for (size_t k = 0; k + 1 < n; k++) {
			const u16 a = (u16)(base + 2 * k), b = (u16)(a + 1), d = (u16)(a + 2), e = (u16)(a + 3);
			p.indices.insert(p.indices.end(), { a, b, e, a, e, d });
		}
	}

	// the vertical face on the `face` side of [x0, x1] × [z0, z1], from y0 up to y1
	// `low` and `high`: how lit its bottom and top edges are
	void side(float x0, float x1, float z0, float z1, float y0, float y1, Face face, video::SColorf colour,
			float low = 1, float high = 1)
	{
		if (y1 <= y0)
			return;
		const float lit[4] = { low, high, high, low }; // each case below runs bottom, top, top, bottom
		switch (face) {
		case EAST:  quad({ { x1, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x1, y0, z1 } }, face, lit, colour); break;
		case WEST:  quad({ { x0, y0, z1 }, { x0, y1, z1 }, { x0, y1, z0 }, { x0, y0, z0 } }, face, lit, colour); break;
		case NORTH: quad({ { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 }, { x0, y0, z1 } }, face, lit, colour); break;
		case SOUTH: quad({ { x0, y0, z0 }, { x0, y1, z0 }, { x1, y1, z0 }, { x1, y0, z0 } }, face, lit, colour); break;
		default: break;
		}
	}

private:
	// a new part, the block's being built
	int started()
	{
		Mesh::Part &p = mesh.parts.emplace_back();
		p.block = block;
		p.quarter = quarterOf(block);
		return (int)mesh.parts.size() - 1;
	}
	std::array<int, BLOCKS * BLOCKS> m_last = filled(); // each block's part being filled
	static std::array<int, BLOCKS * BLOCKS> filled()
	{
		std::array<int, BLOCKS * BLOCKS> a;
		a.fill(-1);
		return a;
	}
};

// A plant's colour, 0xRRGGBB, as the near world draws it.
inline video::SColorf rgb(u32 c)
{
	return video::SColorf(((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f, 1);
}

// How a crown voxel's own shade is drawn: baked into its vertices (the Planetarium's shader knows nothing of it), or by
// far_globe_shader from where it is, so neighbouring faces alike in all else merge into one quad (plant_merge.h)
enum class Shading { Baked, Shader };

// A tile's plant voxels (Tile::plants): cubes a cell across, each face drawn where no voxel's beside it.
void plants(Builder &b, const Tile &tile, const Palette &palette, Shading shading);

} // namespace far::faces
