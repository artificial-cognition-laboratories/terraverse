// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2023 Vitaliy Lobachevskiy

#include "tests/unit/unit.h"

#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/items/inventory.h" // ItemStack
#include "src/engine/platform/base/dummygamedef.h"
#include "src/client/render/map/mesh/content_mapblock.h"
#include "src/client/render/map/mesh/mapblock_mesh.h"
#include "src/client/render/map/mesh/collector.h"
#include "src/client/render/map/mesh/node_visuals.h"
#include <memory>
#include "tests/unit/mesh_compare.h"
#include "tests/unit/mesh_gamedef.h"
#include "src/engine/runtime/sim/ground/ground.h" // Terraverse
#include "library/universe/form/shape/shape.h" // Terraverse
#include "src/engine/platform/base/noise.h"
#include <array>
#include <map>

namespace {

void set_light_decode_table();

} // namespace

namespace quad {
	constexpr float h = BS / 2.0f;
	const Quad zp{{{{-h, -h, h}, {0, 0, 1}, 0, {1, 1}}, {{h, -h, h}, {0, 0, 1}, 0, {0, 1}}, {{h, h, h}, {0, 0, 1}, 0, {0, 0}}, {{-h, h, h}, {0, 0, 1}, 0, {1, 0}}}};
	const Quad yp{{{{-h, h, -h}, {0, 1, 0}, 0, {0, 1}}, {{-h, h, h}, {0, 1, 0}, 0, {0, 0}}, {{h, h, h}, {0, 1, 0}, 0, {1, 0}}, {{h, h, -h}, {0, 1, 0}, 0, {1, 1}}}};
	const Quad xp{{{{h, -h, -h}, {1, 0, 0}, 0, {0, 1}}, {{h, h, -h}, {1, 0, 0}, 0, {0, 0}}, {{h, h, h}, {1, 0, 0}, 0, {1, 0}}, {{h, -h, h}, {1, 0, 0}, 0, {1, 1}}}};
	const Quad zn{{{{-h, -h, -h}, {0, 0, -1}, 0, {0, 1}}, {{-h, h, -h}, {0, 0, -1}, 0, {0, 0}}, {{h, h, -h}, {0, 0, -1}, 0, {1, 0}}, {{h, -h, -h}, {0, 0, -1}, 0, {1, 1}}}};
	const Quad yn{{{{-h, -h, -h}, {0, -1, 0}, 0, {0, 0}}, {{h, -h, -h}, {0, -1, 0}, 0, {1, 0}}, {{h, -h, h}, {0, -1, 0}, 0, {1, 1}}, {{-h, -h, h}, {0, -1, 0}, 0, {0, 1}}}};
	const Quad xn{{{{-h, -h, -h}, {-1, 0, 0}, 0, {1, 1}}, {{-h, -h, h}, {-1, 0, 0}, 0, {0, 1}}, {{-h, h, h}, {-1, 0, 0}, 0, {0, 0}}, {{-h, h, -h}, {-1, 0, 0}, 0, {1, 0}}}};
}

TEST_CASE("MapblockMeshGenerator: a simple node draws all six faces")
{
	set_light_decode_table();
	MockGameDef gamedef;
	content_t stone = gamedef.addSimpleNode("stone", 42);
	gamedef.finalize();

	MeshMakeData data = gamedef.makeSingleNodeMMD();
	data.m_vmanip.setNode({0, 0, 0}, {stone, 0, 0});

	MeshCollector col{{}};
	MapblockMeshGenerator mg{&data, &col};
	mg.generate();
	CHECK((std::size_t)(col.prebuffers[0].size()) == (std::size_t)(1));
	CHECK((std::size_t)(col.prebuffers[1].size()) == (std::size_t)(0));

	auto &&buf = col.prebuffers[0][0];
	CHECK((u32)(buf.layer.texture_id) == (u32)(42));
	CHECK(checkMeshEqual(buf.vertices, buf.indices, {quad::xn, quad::xp, quad::yn, quad::yp, quad::zn, quad::zp}));
}

TEST_CASE("MapblockMeshGenerator: a surrounded node hides the face toward its neighbour")
{
	set_light_decode_table();
	MockGameDef gamedef;
	content_t stone = gamedef.addSimpleNode("stone", 42);
	content_t wood = gamedef.addSimpleNode("wood", 13);
	gamedef.finalize();

	MeshMakeData data = gamedef.makeSingleNodeMMD();
	data.m_vmanip.setNode({0, 0, 0}, {stone, 0, 0});
	data.m_vmanip.setNode({1, 0, 0}, {wood, 0, 0});

	MeshCollector col{{}};
	MapblockMeshGenerator mg{&data, &col};
	mg.generate();
	CHECK((std::size_t)(col.prebuffers[0].size()) == (std::size_t)(1));
	CHECK((std::size_t)(col.prebuffers[1].size()) == (std::size_t)(0));

	auto &&buf = col.prebuffers[0][0];
	CHECK((u32)(buf.layer.texture_id) == (u32)(42));
	CHECK(checkMeshEqual(buf.vertices, buf.indices, {quad::xn, quad::yn, quad::yp, quad::zn, quad::zp}));
}

TEST_CASE("MapblockMeshGenerator: the same liquid beside itself hides the face between")
{
	set_light_decode_table();
	MockGameDef gamedef;
	auto water = gamedef.addLiquidSource("water", 42);
	gamedef.finalize();

	MeshMakeData data = gamedef.makeSingleNodeMMD();
	data.m_vmanip.setNode({0, 0, 0}, {water, 0, 0});
	data.m_vmanip.setNode({1, 0, 0}, {water, 0, 0});

	MeshCollector col{{}};
	MapblockMeshGenerator mg{&data, &col};
	mg.generate();
	CHECK((std::size_t)(col.prebuffers[0].size()) == (std::size_t)(1));
	CHECK((std::size_t)(col.prebuffers[1].size()) == (std::size_t)(0));

	auto &&buf = col.prebuffers[0][0];
	CHECK((u32)(buf.layer.texture_id) == (u32)(42));
	CHECK(checkMeshEqual(buf.vertices, buf.indices, {quad::xn, quad::yn, quad::yp, quad::zn, quad::zp}));
}

TEST_CASE("MapblockMeshGenerator: different liquids beside each other keep the face between")
{
	set_light_decode_table();
	MockGameDef gamedef;
	auto water = gamedef.addLiquidSource("water", 42);
	auto lava = gamedef.addLiquidSource("lava", 13);
	gamedef.finalize();

	MeshMakeData data = gamedef.makeSingleNodeMMD();
	data.m_vmanip.setNode({0, 0, 0}, {water, 0, 0});
	data.m_vmanip.setNode({0, 0, 1}, {lava, 0, 0});

	MeshCollector col{{}};
	MapblockMeshGenerator mg{&data, &col};
	mg.generate();
	CHECK((std::size_t)(col.prebuffers[0].size()) == (std::size_t)(1));
	CHECK((std::size_t)(col.prebuffers[1].size()) == (std::size_t)(0));

	auto &&buf = col.prebuffers[0][0];
	CHECK((u32)(buf.layer.texture_id) == (u32)(42));
	CHECK(checkMeshEqual(buf.vertices, buf.indices, {quad::xn, quad::xp, quad::yn, quad::yp, quad::zn, quad::zp}));
}


/*
	Terraverse: a block of rough ground, dirt (loose) and some stone, meshed.
	Straight down, a ray meets the voxel column the rule gives (what
	collision will stand on); slanting, it reaches the mesh through no ground
	(a crack would let it through to a surface beyond). With the walls at the
	block's sides not drawn, or the risers between columns, the slanting rays
	fail.
*/
TEST_CASE("MapblockMeshGenerator: smoothed ground has no holes")
{
	set_light_decode_table();
	MockGameDef gamedef;
	const content_t stone = gamedef.addSimpleNode("stone", 42);
	const content_t dirt = gamedef.addSimpleNode("dirt", 13, true);
	gamedef.finalize();
	gamedef.node_mgr()->smooth_ground = true;
	gamedef.node_mgr()->ground_natural = false; // the field's surface is what's drawn

	const s16 N = 16, M = 6, MY = 32; // the block, and a margin round it (up and down: the field's reach)
	std::map<std::pair<int, int>, std::pair<int, bool>> columns; // top, solid
	for (int x = -M; x < N + M; x++)
		for (int z = -M; z < N + M; z++) {
			float n = noise2d_value(x / 4.f, z / 4.f, 7) + 0.6f * noise2d(x, z, 11);
			columns[{ x, z }] = { 8 + int(std::floor(n * 2)), noise2d(x * 5, z * 5, 13) > 0.75f };
		}

	MeshMakeData data{gamedef.ndef(), N, MeshGrid{1}};
	data.m_smooth_lighting = true;
	data.m_enable_water_reflections = false;
	data.m_blockpos = {0, 0, 0};
	for (s16 x = -M; x < N + M; x++)
	for (s16 y = -MY; y < N + MY; y++)
	for (s16 z = -M; z < N + M; z++) {
		auto [top, solid] = columns[{ x, z }];
		data.m_vmanip.setNode({x, y, z}, {content_t(y < top ? (solid ? stone : dirt) : CONTENT_AIR), 0, 0});
	}

	MeshCollector col{{}};
	MapblockMeshGenerator mg{&data, &col};
	mg.generate();
	std::vector<std::array<v3f, 3>> triangles;
	for (auto &layer : col.prebuffers)
		for (auto &buf : layer)
			for (size_t i = 0; i + 2 < buf.indices.size(); i += 3)
				triangles.push_back({ buf.vertices[buf.indices[i]].Pos / BS,
						buf.vertices[buf.indices[i + 1]].Pos / BS, buf.vertices[buf.indices[i + 2]].Pos / BS });

	// the ground's surface at (x, z), in node units (a node's centre at its
	// position): a smoothed column's field, a cube's top
	const ground::Ground ground(*gamedef.ndef());
	auto get = [&](v3s16 p) { return data.m_vmanip.getNodeNoExNoEmerge(p); };
	auto surface = [&](float x, float z) {
		int cx = int(std::floor(x + 0.5f)), cz = int(std::floor(z + 0.5f));
		int top = columns[{ cx, cz }].first;
		auto t = ground.top(get, v3s16(cx, top - 1, cz));
		float h = t ? t->height(x + 0.5f - cx, z + 0.5f - cz) : 1.f;
		return top - 1.5f + h;
	};
	// the first hit along a ray, if any (both faces)
	auto hit = [&](v3f o, v3f d) -> std::optional<v3f> {
		std::optional<float> best;
		for (const auto &t : triangles) {
			v3f e1 = t[1] - t[0], e2 = t[2] - t[0], pv = d.crossProduct(e2);
			float det = e1.dotProduct(pv);
			if (std::fabs(det) < 1e-9f)
				continue;
			v3f tv = o - t[0];
			float u = tv.dotProduct(pv) / det;
			if (u < -1e-5f || u > 1 + 1e-5f)
				continue;
			v3f qv = tv.crossProduct(e1);
			float v = d.dotProduct(qv) / det;
			if (v < -1e-5f || u + v > 1 + 1e-5f)
				continue;
			float k = e2.dotProduct(qv) / det;
			if (k > 0 && (!best || k < *best))
				best = k;
		}
		if (!best)
			return std::nullopt;
		return o + d * *best;
	};

	PseudoRandom random(5);
	auto in = [&](float margin) { return -0.5f + margin + random.next() / 32767.f * (N - 2 * margin); };
	int shaped = 0;
	for (int r = 0; r < 1000; r++) {
		float x = in(0.01f), z = in(0.01f);
		// off the edges between voxel columns, where a riser stands
		auto off = [](float v) {
			float f = (v + 0.5f) * ground::STEPS;
			f -= std::floor(f);
			return f > 1e-2f && f < 1 - 1e-2f;
		};
		if (!off(x) || !off(z))
			continue;
		auto p = hit(v3f(x, 40, z), v3f(0, -1, 0));
		REQUIRE(p);
		CHECK(std::fabs(p->Y - surface(x, z)) < 1e-3f);
		shaped += std::fabs(p->Y - std::round(p->Y + 0.5f) + 0.5f) > 1e-3f; // not a whole block
	}
	for (int r = 0; r < 1000; r++) {
		// slanting 30° from straight down in a random direction, from above
		// all the ground (tops 4..11: it stands at most 11.5) to where it
		// meets it at (x, z), if not before: at most 4.6 across, so all of its
		// way down is over the block (outside it nothing's drawn)
		float a = random.next() / 32767.f * 6.2832f;
		v3f d(std::cos(a) * 0.5f, -0.866f, std::sin(a) * 0.5f);
		float x = in(5.f), z = in(5.f);
		v3f aim(x, surface(x, z), z);
		v3f o = aim - d * ((12.f - aim.Y) / 0.866f);
		auto p = hit(o, d);
		REQUIRE(p);
		// all its way there in the open: through no ground (a crack would let
		// it pass through ground to a surface beyond)
		const float length = (*p - o).getLength();
		for (float k = 0; k < length - 1e-2f; k += 0.01f) {
			v3f q = o + d * k;
			float fx = (q.X + 0.5f) * ground::STEPS, fz = (q.Z + 0.5f) * ground::STEPS;
			fx -= std::floor(fx);
			fz -= std::floor(fz);
			if (fx < 1e-2f || fx > 1 - 1e-2f || fz < 1e-2f || fz > 1 - 1e-2f)
				continue; // on a riser: either side's
			CHECK(q.Y > surface(q.X, q.Z) - 1e-3f);
		}
	}
	CHECK(shaped > 500); // enough of it was sloped to mean something
}

/*
	Terraverse: two blocks side by side, one meshed fine and the next coarse
	(detail::Rings's ring between them). Looked at across the
	seam from the coarse side, just over its ground, a ray meets the fine
	side's wall there, never passes under it: its wall stopped at a sloped
	line (Top::beside) above the coarse neighbour's flat top, an open
	triangle at each corner along the ring, the far land showing through.
*/
TEST_CASE("MapblockMeshGenerator: no holes where detail changes")
{
	set_light_decode_table();
	MockGameDef gamedef;
	const content_t dirt = gamedef.addSimpleNode("dirt", 13, true);
	gamedef.finalize();
	gamedef.node_mgr()->smooth_ground = true;
	gamedef.node_mgr()->ground_natural = false;

	const s16 N = 16, M = 6, MY = 32; // (up and down: the field's reach)
	std::map<std::pair<int, int>, int> tops;
	for (int x = -M; x < 2 * N + M; x++)
		for (int z = -M; z < N + M; z++)
			tops[{ x, z }] = 8 + int(std::floor(2 * noise2d_value(x / 3.f, z / 3.f, 7) + noise2d(x, z, 11)));

	// each detail against the next coarser (detail::Rings's ladder: 1, 2, 4, 8, 16), and
	// the finest against the coarsest two (a ring narrower than a mesh skips a rung)
	const std::pair<u8, u8> pairs[] = { { 1, 2 }, { 2, 4 }, { 4, 8 }, { 8, 16 }, { 1, 4 }, { 1, 16 } };
	for (auto [fine, coarse] : pairs) {
		std::vector<std::array<v3f, 3>> triangles;
		// the block at x = 16·bx, meshed at `detail`
		const auto mesh = [&](s16 bx, u8 detail) {
			MeshMakeData data{gamedef.ndef(), N, MeshGrid{1}};
			data.m_smooth_lighting = true;
			data.m_enable_water_reflections = false;
			data.m_blockpos = {bx, 0, 0};
			data.m_detail = detail;
			for (s16 x = N * bx - M; x < N * (bx + 1) + M; x++)
			for (s16 y = -MY; y < N + MY; y++)
			for (s16 z = -M; z < N + M; z++)
				data.m_vmanip.setNode({x, y, z}, {content_t(y < tops[{ x, z }] ? dirt : CONTENT_AIR), 0, 0});
			MeshCollector col{{}};
			MapblockMeshGenerator mg{&data, &col};
			mg.generate();
			const v3f origin(N * bx, 0, 0);
			for (auto &layer : col.prebuffers)
				for (auto &buf : layer)
					for (size_t i = 0; i + 2 < buf.indices.size(); i += 3)
						triangles.push_back({ buf.vertices[buf.indices[i]].Pos / BS + origin,
								buf.vertices[buf.indices[i + 1]].Pos / BS + origin, buf.vertices[buf.indices[i + 2]].Pos / BS + origin });
		};

		auto hit = [&](v3f o, v3f d) -> std::optional<v3f> {
			std::optional<float> best;
			for (const auto &t : triangles) {
				v3f e1 = t[1] - t[0], e2 = t[2] - t[0], pv = d.crossProduct(e2);
				float det = e1.dotProduct(pv);
				if (std::fabs(det) < 1e-9f)
					continue;
				v3f tv = o - t[0];
				float u = tv.dotProduct(pv) / det;
				if (u < -1e-5f || u > 1 + 1e-5f)
					continue;
				v3f qv = tv.crossProduct(e1);
				float v = d.dotProduct(qv) / det;
				if (v < -1e-5f || u + v > 1 + 1e-5f)
					continue;
				float k = e2.dotProduct(qv) / det;
				if (k > 0 && (!best || k < *best))
					best = k;
			}
			if (!best)
				return std::nullopt;
			return o + d * *best;
		};

		triangles.clear();
		mesh(0, fine);
		mesh(1, coarse);
		const float seam = N - 0.5f; // between node 15 (fine) and 16 (coarse)
		int looked = 0;
		for (int k = 0; k < 200; k++) {
			const float z = 0.03f + k * (N - 1.06f) / 200;
			// the coarse side's ground just past the seam, and the fine side's just before it
			const auto low = hit(v3f(seam + 0.02f, 40, z), v3f(0, -1, 0));
			const auto high = hit(v3f(seam - 0.02f, 40, z), v3f(0, -1, 0));
			REQUIRE((low && high));
			// across the seam, over the coarse ground and under the fine
			for (float y = low->Y + 0.01f; y < high->Y - 0.01f; y += 0.02f) {
				const auto p = hit(v3f(seam + 0.4f, y, z), v3f(-1, 0, 0));
				CHECK_MESSAGE((p && p->X > seam - 1e-3f), (int)fine, " against ", (int)coarse, ": at z ", z, ", ", y,
						" up, a ray passes under the fine side's wall to x ", p ? p->X : -1.f);
				looked++;
			}
		}
	CHECK_MESSAGE(looked > 100, "at detail ", (int)coarse, " only ", looked, " heights looked across: not enough of the seam had the coarse side lower");
	}
}

/*
	Terraverse: a cut node draws exactly its open surface: every face of a
	sixteenth with nothing across it, and no other; against a whole cube,
	that side's faces are hidden, and the cube draws its whole face toward
	the cut node (it covers only some of it).
*/
TEST_CASE("MapblockMeshGenerator: a cut node draws exactly its open surface")
{
	set_light_decode_table();
	using shape::STEPS;
	MockGameDef gamedef;
	const content_t stone = gamedef.addSimpleNode("stone", 42);
	gamedef.finalize();

	shape::Shape cut = shape::Shape::whole();
	for (s16 x = 0; x < STEPS; x++)
		for (s16 y = 0; y < STEPS; y++)
			for (s16 z = 0; z < STEPS; z++)
				if (noise3d_value(x / 3.f, y / 3.f, z / 3.f, 21) > 0.1f)
					cut.set({ x, y, z }, false);

	// the open faces of the shape, in sixteenths squared; with a cube at +x,
	// none on that side
	auto open = [&](bool cube_east) {
		int n = 0;
		for (s16 x = 0; x < STEPS; x++)
			for (s16 y = 0; y < STEPS; y++)
				for (s16 z = 0; z < STEPS; z++) {
					if (!cut.has({ x, y, z }))
						continue;
					for (v3s16 d : { v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 1, 0),
							v3s16(0, -1, 0), v3s16(0, 0, 1), v3s16(0, 0, -1) }) {
						const v3s16 c = v3s16(x, y, z) + d;
						if (shape::Shape::inside(c))
							n += !cut.has(c);
						else
							n += !(cube_east && d.X == 1);
					}
				}
		return n;
	};
	// the mesh's area, in sixteenths squared
	auto area = [](MeshCollector &col) {
		double a = 0;
		for (auto &layer : col.prebuffers)
			for (auto &buf : layer)
				for (size_t i = 0; i + 2 < buf.indices.size(); i += 3) {
					const v3f p0 = buf.vertices[buf.indices[i]].Pos / BS * STEPS;
					const v3f p1 = buf.vertices[buf.indices[i + 1]].Pos / BS * STEPS;
					const v3f p2 = buf.vertices[buf.indices[i + 2]].Pos / BS * STEPS;
					a += (p1 - p0).crossProduct(p2 - p0).getLength() / 2;
				}
		return int(std::lround(a));
	};

	for (bool cube_east : { false, true }) {
		MeshMakeData data = gamedef.makeSingleNodeMMD();
		data.m_vmanip.setNode({ 0, 0, 0 }, { stone, 0, 0 });
		if (cube_east)
			data.m_vmanip.setNode({ 1, 0, 0 }, { stone, 0, 0 });
		data.m_shapes.emplace(v3s16(0, 0, 0), cut);
		MeshCollector col{{}};
		MapblockMeshGenerator mg{&data, &col};
		mg.generate();
		CHECK((int)(area(col)) == (int)(open(cube_east)));
	}

	// a whole cube beside the cut node draws its face toward it
	MeshMakeData data = gamedef.makeSingleNodeMMD();
	data.m_vmanip.setNode({ 0, 0, 0 }, { stone, 0, 0 });
	data.m_vmanip.setNode({ 1, 0, 0 }, { stone, 0, 0 });
	data.m_shapes.emplace(v3s16(1, 0, 0), cut);
	MeshCollector col{{}};
	MapblockMeshGenerator mg{&data, &col};
	mg.generate();
	CHECK((int)(area(col)) == (int)(6 * STEPS * STEPS));
}

// Building at quarters (sprint 202): a cut node held as quarters is drawn on the 4³ grid where what's across is at
// quarters too; what it draws is what the same shape held at sixteenths draws, beside whatever's there.
TEST_CASE("MapblockMeshGenerator: a cut node held as quarters draws what it does at sixteenths")
{
	set_light_decode_table();
	using shape::STEPS;
	MockGameDef gamedef;
	const content_t stone = gamedef.addSimpleNode("stone", 42);
	gamedef.finalize();
	const auto sixteenths = [](shape::Shape s) {
		const bool was = s.has({ 0, 0, 0 });
		s.set({ 0, 0, 0 }, !was);
		s.set({ 0, 0, 0 }, was);
		return s;
	};
	// the mesh's area facing each way (+x −x +y −y +z −z), in sixteenths squared
	const auto areas = [](MeshCollector &col) {
		std::array<long, 6> a{};
		for (auto &layer : col.prebuffers)
			for (auto &buf : layer)
				for (size_t i = 0; i + 2 < buf.indices.size(); i += 3) {
					const v3f p0 = buf.vertices[buf.indices[i]].Pos / BS * STEPS;
					const v3f p1 = buf.vertices[buf.indices[i + 1]].Pos / BS * STEPS;
					const v3f p2 = buf.vertices[buf.indices[i + 2]].Pos / BS * STEPS;
					const v3f n = (p1 - p0).crossProduct(p2 - p0);
					const int axis = std::abs(n.X) > std::abs(n.Y) && std::abs(n.X) > std::abs(n.Z) ? 0 : std::abs(n.Y) > std::abs(n.Z) ? 1 : 2;
					const float along = axis == 0 ? n.X : axis == 1 ? n.Y : n.Z;
					a[axis * 2 + (along > 0 ? 0 : 1)] += std::lround(n.getLength() / 2);
				}
		return a;
	};
	const auto drawn = [&](const shape::Shape &self, const shape::Shape &east, const shape::Shape &west) {
		MeshMakeData data = gamedef.makeSingleNodeMMD();
		for (const v3s16 p : { v3s16(0, 0, 0), v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 0, 1) })
			data.m_vmanip.setNode(p, { stone, 0, 0 }); // (and a whole cube north)
		data.m_shapes.emplace(v3s16(0, 0, 0), self);
		data.m_shapes.emplace(v3s16(1, 0, 0), east);
		data.m_shapes.emplace(v3s16(-1, 0, 0), west);
		MeshCollector col{{}};
		MapblockMeshGenerator mg{&data, &col};
		mg.generate();
		return areas(col);
	};
	for (int seed = 0; seed < 8; seed++) {
		CAPTURE(seed);
		// a random half of the quarters, each side
		uint64_t q[3] = {};
		for (int i = 0; i < 64; i++)
			for (int k = 0; k < 3; k++)
				if (noise3d_value(i, k, seed, 7) > 0)
					q[k] |= uint64_t(1) << i;
		const shape::Shape self = shape::Shape::ofQuarters(q[0] | 1), east = shape::Shape::ofQuarters(q[1] | 1);
		// west held at sixteenths always: its side of ours is drawn at sixteenths
		const shape::Shape west = sixteenths(shape::Shape::ofQuarters(q[2] | 1));
		CHECK(drawn(self, east, west) == drawn(sixteenths(self), sixteenths(east), west));
	}
}

TEST_CASE("MapblockMeshGenerator: a whole cube under a cut node that fills its side draws no face toward it")
{
	set_light_decode_table();
	MockGameDef gamedef;
	const content_t stone = gamedef.addSimpleNode("stone", 42);
	gamedef.finalize();
	for (const bool fills : { true, false }) {
		MeshMakeData data = gamedef.makeSingleNodeMMD();
		data.m_vmanip.setNode({ 0, 0, 0 }, { stone, 0, 0 });
		data.m_vmanip.setNode({ 0, 1, 0 }, { stone, 0, 0 });
		// over it, its lower half (fills its bottom), or its upper half (doesn't)
		data.m_shapes.emplace(v3s16(0, 1, 0), shape::Shape::ofQuarters(fills ? 0x00000000FFFFFFFFull : 0xFFFFFFFF00000000ull));
		MeshCollector col{{}};
		MapblockMeshGenerator mg{&data, &col};
		mg.generate();
		// the cube's top face, at y ½ (BS / 2), facing up
		bool top = false;
		for (auto &layer : col.prebuffers)
			for (auto &buf : layer)
				for (const auto &v : buf.vertices)
					top |= v.Normal.Y > 0.5f && std::abs(v.Pos.Y - BS / 2) < 0.01f;
		CHECK(top == !fills);
	}
}

namespace {

void set_light_decode_table()
{
	u8 table[LIGHT_SUN + 1] = {
		0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
		0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF,
	};
	memcpy(const_cast<u8 *>(light_decode_table), table, sizeof(table));
}

} // namespace
