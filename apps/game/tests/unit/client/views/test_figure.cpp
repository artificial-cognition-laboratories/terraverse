// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"
#include "src/client/world/player/motion.h"

#include "library/universe/entities/figure/figure.h"
#include "src/client/views/figure/figure_mesh.h"
#include <cmath>

using namespace figure;

/*
	The figure as the wiki's scenes and the inventory draw it
	(views/figure/figure_mesh): a closed box for every bone, standing on the
	origin a person tall, each face wound to look out of its box and lit from
	above, and moved whole by where it's placed.
*/
namespace {

constexpr size_t FACES = 6, CORNERS = 4, BOX_VERTICES = FACES * CORNERS, BOX_INDICES = FACES * 6;

Bones standing();
size_t boxes(const Bones &b);
v3f middle(const figure_mesh::Mesh &mesh, size_t box);

} // namespace

// Six faces of two triangles for each of the skeleton's boxes, nothing else
TEST_CASE("Figure: a box for every bone")
{
	const Bones b = standing();
	const figure_mesh::Mesh mesh = figure_mesh::build(b, core::IdentityMatrix);
	CHECK(boxes(b) > 10);
	CHECK(mesh.vertices.size() == boxes(b) * BOX_VERTICES);
	CHECK(mesh.indices.size() == boxes(b) * BOX_INDICES);
	for (u16 i : mesh.indices)
		CHECK(i < mesh.vertices.size());
}

// A lining takes its bone's box, and no other's
TEST_CASE("Figure: lined where something's worn")
{
	const figure_mesh::Mesh bare = figure_mesh::build(standing(), core::IdentityMatrix),
			lined = figure_mesh::build(standing(), core::IdentityMatrix, { { "forearm.l", 0x101010 } });
	REQUIRE(bare.vertices.size() == lined.vertices.size());
	size_t changed = 0;
	for (size_t i = 0; i < bare.vertices.size(); i++)
		changed += bare.vertices[i].Color != lined.vertices[i].Color;
	CHECK(changed == BOX_VERTICES);
}

// Its feet on the origin, its head a person's height over them, about its
// middle side to side
TEST_CASE("Figure: stands a person tall")
{
	const figure_mesh::Mesh mesh = figure_mesh::build(standing(), core::IdentityMatrix);
	v3f lo(1e9f), hi(-1e9f);
	for (const video::S3DVertex &v : mesh.vertices) {
		lo = v3f(std::min(lo.X, v.Pos.X), std::min(lo.Y, v.Pos.Y), std::min(lo.Z, v.Pos.Z));
		hi = v3f(std::max(hi.X, v.Pos.X), std::max(hi.Y, v.Pos.Y), std::max(hi.Z, v.Pos.Z));
	}
	CHECK(std::abs(lo.Y) < 0.1f);
	CHECK((hi.Y > 1.6f && hi.Y < 2.1f));
	CHECK((std::abs(lo.X + hi.X) < 0.2f && hi.X - lo.X < 1.2f));
}

// Every triangle is wound clockwise seen from outside its box (Irrlicht's
// left-handed front face), so back-face culling hides only the insides
TEST_CASE("Figure: faces look out")
{
	const figure_mesh::Mesh mesh = figure_mesh::build(standing(), core::IdentityMatrix);
	int out = 0, in = 0;
	for (size_t t = 0; t < mesh.indices.size(); t += 3) {
		const v3f a = mesh.vertices[mesh.indices[t]].Pos, b = mesh.vertices[mesh.indices[t + 1]].Pos,
				c = mesh.vertices[mesh.indices[t + 2]].Pos;
		const v3f from = (a + b + c) / 3 - middle(mesh, t / BOX_INDICES);
		((b - a).crossProduct(c - a).dotProduct(from) > 0 ? out : in)++;
	}
	CHECK((out > 0 && in == 0));
}

// A box's top is lighter than its bottom, in every bone
TEST_CASE("Figure: lit from above")
{
	const figure_mesh::Mesh mesh = figure_mesh::build(standing(), core::IdentityMatrix);
	for (size_t box = 0; box < mesh.vertices.size() / BOX_VERTICES; box++) {
		const video::SColor top = mesh.vertices[box * BOX_VERTICES].Color, bottom = mesh.vertices[box * BOX_VERTICES + CORNERS].Color;
		CHECK(top.getRed() + top.getGreen() + top.getBlue() > bottom.getRed() + bottom.getGreen() + bottom.getBlue());
	}
}

// `root` moves all of it: the same figure, every corner shifted alike
TEST_CASE("Figure: placed whole")
{
	const Bones b = standing();
	core::matrix4 root;
	root.setTranslation(v3f(3, -2, 5));
	const figure_mesh::Mesh here = figure_mesh::build(b, core::IdentityMatrix), there = figure_mesh::build(b, root);
	CHECK(there.vertices.size() == here.vertices.size());
	for (size_t i = 0; i < here.vertices.size(); i++)
		CHECK(there.vertices[i].Pos.getDistanceFrom(here.vertices[i].Pos + v3f(3, -2, 5)) < 1e-4f);
}

namespace {

// Standing still on flat ground, settled
Bones standing()
{
	const std::unique_ptr<figure::Library> motion = loadMotion();
	Posing posing(*motion);
	Contacts contacts;
	Bones b;
	for (int i = 0; i < 120; i++)
		b = posing.pose(1 / 60.f, v3f(0), 0, false, Stance::STAND, 0, std::nullopt, 0, contacts,
				[](v3f) { return 0.f; }, [](v3f, float) { return v3f(0); });
	return b;
}

size_t boxes(const Bones &b)
{
	size_t n = 0;
	figure::eachBoneBox(b, [&](const core::matrix4 &, v3f, v3f, BoneColour) { n++; });
	return n;
}

v3f middle(const figure_mesh::Mesh &mesh, size_t box)
{
	v3f sum(0);
	for (size_t k = 0; k < BOX_VERTICES; k++)
		sum += mesh.vertices[box * BOX_VERTICES + k].Pos;
	return sum / (float)BOX_VERTICES;
}

} // namespace
