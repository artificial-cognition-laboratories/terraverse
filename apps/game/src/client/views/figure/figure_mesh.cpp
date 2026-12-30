// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/figure/figure_mesh.h"
#include "src/client/render/items/fitting.h"
#include <IVideoDriver.h>
#include <SMaterial.h>

namespace figure_mesh {

namespace {

// A box's faces: which way each looks, its two half-axes, and how lit (from above, a little from the front)
struct Face
{
	v3f normal, u, v;
	float light;
};
constexpr Face FACES[] = {
	{ { 0, 1, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, 1.0f }, { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, -1 }, 0.45f },
	{ { 1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 }, 0.72f }, { { -1, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }, 0.86f },
	{ { 0, 0, 1 }, { -1, 0, 0 }, { 0, 1, 0 }, 0.6f }, { { 0, 0, -1 }, { 1, 0, 0 }, { 0, 1, 0 }, 0.8f },
};

video::SColor shaded(u32 rgb, float light);
float lightOn(v3f normal);
u32 dyed(figure::BoneColour colour);

} // namespace

Mesh build(const figure::Bones &bones, const core::matrix4 &root, const Linings &linings)
{
	Mesh out;
	figure::eachBonePlaced(bones, [&](const figure::Bone &bone, const core::matrix4 &at) {
		if (!bone.boxed)
			return;
		const auto lining = linings.find(bone.name);
		const u32 colour = lining == linings.end() ? dyed(bone.colour) : lining->second;
		const core::matrix4 m = root * at;
		const v3f h = bone.size * 0.5f;
		for (const Face &f : FACES) {
			const v3f mid = bone.centre + v3f(f.normal.X * h.X, f.normal.Y * h.Y, f.normal.Z * h.Z);
			const v3f u(f.u.X * h.X, f.u.Y * h.Y, f.u.Z * h.Z), v(f.v.X * h.X, f.v.Y * h.Y, f.v.Z * h.Z);
			const video::SColor c = shaded(colour, f.light);
			const u16 first = (u16)out.vertices.size();
			for (const v3f corner : { mid - u - v, mid + u - v, mid + u + v, mid - u + v }) {
				v3f placed = corner;
				m.transformVect(placed);
				out.vertices.emplace_back(placed, f.normal, c, v2f());
			}
			for (u16 k : { 0, 2, 1, 0, 3, 2 })
				out.indices.push_back(first + k);
		}
	});
	return out;
}

std::vector<Mesh> fitted(const worn::Piece &piece, int side)
{
	const Fitting fit(piece, side);
	std::vector<Mesh> out;
	for (const voxels::Face &f : voxels::faces(piece.voxels)) {
		if (out.empty() || out.back().vertices.size() + f.corners.size() > 0xFFFF)
			out.emplace_back();
		Mesh &mesh = out.back();
		const u16 first = (u16)mesh.vertices.size();
		const v3f normal = fit.way(f.normal);
		const video::SColor c = shaded(f.colour, lightOn(normal));
		for (const v3f &corner : f.corners)
			mesh.vertices.emplace_back(fit.at(corner), normal, c, v2f());
		for (const u16 k : fit.wound())
			mesh.indices.push_back(first + k);
	}
	return out;
}

void draw(video::IVideoDriver *driver, const Mesh &mesh)
{
	video::SMaterial mat;
	mat.MaterialType = video::EMT_SOLID;
	mat.FogEnable = false;
	mat.ColorMask = video::ECP_RGB;
	driver->setMaterial(mat);
	driver->drawVertexPrimitiveList(mesh.vertices.data(), (u32)mesh.vertices.size(), mesh.indices.data(),
			(u32)mesh.indices.size() / 3, video::EVT_STANDARD, scene::EPT_TRIANGLES, video::EIT_16BIT);
}

void ghost(video::IVideoDriver *driver, Mesh mesh, u8 alpha)
{
	for (video::S3DVertex &v : mesh.vertices)
		v.Color.setAlpha(alpha);
	video::SMaterial mat;
	mat.MaterialType = video::EMT_TRANSPARENT_VERTEX_ALPHA;
	mat.FogEnable = false;
	mat.ZWriteEnable = video::EZW_OFF; // (the figure in front of it isn't hidden by it)
	driver->setMaterial(mat);
	driver->drawVertexPrimitiveList(mesh.vertices.data(), (u32)mesh.vertices.size(), mesh.indices.data(),
			(u32)mesh.indices.size() / 3, video::EVT_STANDARD, scene::EPT_TRIANGLES, video::EIT_16BIT);
}

namespace {

u32 dyed(figure::BoneColour colour)
{
	const figure::Dye d = figure::dye(colour);
	return (u32)d.r << 16 | (u32)d.g << 8 | d.b;
}

video::SColor shaded(u32 rgb, float light)
{
	const video::SColor c(rgb);
	return video::SColor(255, (u32)(c.getRed() * light), (u32)(c.getGreen() * light), (u32)(c.getBlue() * light));
}

// How lit the box's face looking that way is
float lightOn(v3f normal)
{
	const Face *best = &FACES[0];
	for (const Face &f : FACES)
		if (f.normal.dotProduct(normal) > best->normal.dotProduct(normal))
			best = &f;
	return best->light;
}

} // namespace

} // namespace figure_mesh
