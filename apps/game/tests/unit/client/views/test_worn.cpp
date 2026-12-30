// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "tests/unit/unit.h"

#include "src/client/render/items/fitting.h"
#include "src/client/views/figure/figure_mesh.h"
#include "src/engine/build/define/items/worn.h"
#include "src/engine/platform/base/exceptions.h"
#include <sstream>

/*
	What's worn, on the figure (sprint 205): a piece drawn once is worn on both sides of a pair, away from the body on
	each, ahead of it is ahead, and its faces look outward however it's mirrored.
*/
namespace {

constexpr u8 HEAD = 0, THIGH = 6;
constexpr float SIXTEENTH = figure::FIGURE_SCALE / 16;

// One sixteenth, its corner there, in a bone's frame
worn::Piece cube(u8 bone, v3f at)
{
	return { .bone = bone, .at = at, .voxels = voxels::Voxels::make({ 2, 2, 2 }, { 0xb2bac4 }, std::vector<u8>(8, 1), voxels::Grain::THIRTY_SECOND) };
}

v3f middle(const figure_mesh::Mesh &mesh)
{
	v3f sum;
	for (const video::S3DVertex &v : mesh.vertices)
		sum += v.Pos;
	return sum / (float)mesh.vertices.size();
}

} // namespace

TEST_CASE("Worn: a pair's piece is away from the body on both sides, a head's to the viewer's right")
{
	const worn::Piece outside = cube(THIGH, v3f(2, -1, 3));
	const v3f right = middle(figure_mesh::fitted(outside, 0).at(0)), left = middle(figure_mesh::fitted(outside, 1).at(0));
	CHECK(right.X == doctest::Approx(2.5f * SIXTEENTH)); // (the figure's right is +x)
	CHECK(left.X == doctest::Approx(-2.5f * SIXTEENTH));
	for (const v3f &at : { right, left }) {
		CHECK(at.Y == doctest::Approx(-0.5f * SIXTEENTH));
		CHECK(at.Z == doctest::Approx(3.5f * SIXTEENTH));
	}
	CHECK_FALSE(cube(HEAD, v3f(0)).paired());
	CHECK(middle(figure_mesh::fitted(cube(HEAD, v3f(2, 0, 0)), 1).at(0)).X < 0);
}

TEST_CASE("Worn: every face is wound to look out, mirrored or not, as the figure's own boxes are")
{
	for (const int side : { 0, 1 }) {
		CAPTURE(side);
		const figure_mesh::Mesh mesh = figure_mesh::fitted(cube(THIGH, v3f(-1, -1, -1)), side).at(0);
		REQUIRE(mesh.indices.size() == 6 * 4 * 6);
		for (size_t i = 0; i < mesh.indices.size(); i += 3) {
			const video::S3DVertex &a = mesh.vertices[mesh.indices[i]], &b = mesh.vertices[mesh.indices[i + 1]], &c = mesh.vertices[mesh.indices[i + 2]];
			CHECK((b.Pos - a.Pos).crossProduct(c.Pos - a.Pos).dotProduct(a.Normal) > 0);
		}
	}
}

TEST_CASE("Worn: pieces cross the wire whole, and one on no bone is refused")
{
	std::ostringstream os(std::ios::binary);
	worn::Piece lined = cube(THIGH, v3f(-1, 0, 0.5f));
	lined.under = 0x2a1b10;
	worn::serialize(os, { cube(HEAD, v3f(1, 2, 3)), lined });
	std::istringstream is(os.str(), std::ios::binary);
	const std::vector<worn::Piece> back = worn::deSerialize(is);
	REQUIRE(back.size() == 2);
	CHECK(back[0].at == v3f(1, 2, 3));
	CHECK(back[1].bone == THIGH);
	CHECK_FALSE(back[0].under.has_value());
	CHECK(back[1].under == 0x2a1b10);
	CHECK(back[1].voxels == cube(THIGH, v3f(0)).voxels);

	std::ostringstream bad(std::ios::binary);
	worn::serialize(bad, { cube((u8)worn::BONES.size(), v3f(0)) });
	std::istringstream in(bad.str(), std::ios::binary);
	CHECK_THROWS_AS(worn::deSerialize(in), SerializationError);
}
