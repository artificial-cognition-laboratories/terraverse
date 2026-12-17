// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/ground.h"
#include "src/client/views/scenes/kinds/flora.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lab::floragen::ground {

namespace {

// A column of a shape: its top, whole blocks from the foot's (every shape's 0 at the foot), and whether it's rock
struct Column
{
	int32_t top;
	bool rock;
};
using Make = Column (*)(int32_t x, int32_t z, double steep);

// The shapes, each a column's height by where it is (drops fall toward +z, the camera's side, so they're seen
// from the start; the figure stands toward +x, on the plant's own level where it can)
struct Row
{
	Shape shape;
	Make make;
};
int32_t nearest(double v) { return (int32_t)std::lround(v); }
double out(int32_t x, int32_t z) { return std::sqrt((double)(x * x + z * z)); }
const Row ROWS[] = {
	{ { "flat", "Flat" }, [](int32_t, int32_t, double) { return Column{ 0, false }; } },
	{ { "slope", "Slope" }, [](int32_t, int32_t z, double s) { return Column{ nearest(-z * (0.25 + s)), false }; } },
	{ { "bank", "Bank" }, [](int32_t, int32_t z, double s) { return Column{ z >= 2 ? -(1 + nearest(3 * s)) : 0, false }; } },
	{ { "cliff", "Cliff edge" }, [](int32_t, int32_t z, double s) { return Column{ z >= 1 ? -(3 + nearest(9 * s)) : 0, false }; } },
	{ { "ledge", "Ledge" },
		[](int32_t, int32_t z, double s) {
			return Column{ z <= -3 ? 3 + nearest(6 * s) : z >= 3 ? -(3 + nearest(6 * s)) : 0, z <= -3 };
		} },
	{ { "boulder", "Beside a boulder" },
		[](int32_t x, int32_t z, double s) {
			const double big = std::hypot(x + 2.5, z - 0.5), small = std::hypot(x - 1, z + 3);
			return big < 1.8 ? Column{ 1 + nearest(2 * s), true } : small < 1 ? Column{ 1, true } : Column{ 0, false };
		} },
	{ { "hollow", "In a hollow" },
		[](int32_t x, int32_t z, double s) {
			const double r = std::min(out(x, z), 7.0);
			return Column{ nearest((1 + 3 * s) * r * r / 49), false };
		} },
	{ { "knoll", "On a knoll" },
		[](int32_t x, int32_t z, double s) {
			const double r = std::min(out(x, z), 7.0);
			return Column{ -nearest((1 + 3 * s) * r * r / 49), false };
		} },
	{ { "crevice", "In a crevice" }, [](int32_t x, int32_t, double s) { return Column{ x != 0 ? 2 + nearest(4 * s) : 0, x != 0 }; } },
};
const int32_t SIXTEENTHS = 16;
const int32_t BELOW = 2; // blocks of ground drawn under its lowest top
const u32 ROCK = 0x7c7a74;
const float SIDE_DARK = 0.82f, ROCK_DARK = 0.9f; // a side's, under its top; rock under soil

void quad(std::vector<shell::Quads::Quad> &out, v3f c0, v3f c1, v3f c2, v3f c3, v3f normal, u32 rgb);
u32 flecked(u32 rgb, int32_t x, int32_t z, int32_t y);
u32 scaled(u32 rgb, float k);

} // namespace

const std::vector<Shape> &shapes()
{
	static const std::vector<Shape> all = [] {
		std::vector<Shape> out;
		for (const Row &r : ROWS)
			out.push_back(r.shape);
		return out;
	}();
	return all;
}

int shapeOf(const std::string &id)
{
	for (size_t i = 0; i < std::size(ROWS); i++)
		if (id == ROWS[i].shape.id)
			return (int)i;
	throw std::runtime_error("no ground \"" + id + "\"");
}

flora::Ground heights(const Lay &lay)
{
	const Row &row = ROWS[(size_t)lay.shape];
	flora::Ground g;
	g.reach = REACH;
	g.heights.clear();
	for (int32_t z = -REACH; z <= REACH; z++)
		for (int32_t x = -REACH; x <= REACH; x++)
			g.heights.push_back(row.make(x, z, lay.steep).top * SIXTEENTHS);
	return g;
}

Land land(const Lay &lay, int32_t radius, const flora::Site &site)
{
	const Row &row = ROWS[(size_t)lay.shape];
	radius = std::clamp(radius, 1, REACH);
	const auto inside = [&](int32_t x, int32_t z) { return x * x + z * z <= radius * (radius + 1); };
	Land out;
	for (int32_t z = -radius; z <= radius; z++)
		for (int32_t x = -radius; x <= radius; x++)
			if (inside(x, z)) {
				const int32_t top = row.make(x, z, lay.steep).top;
				out.low = std::min(out.low, (float)top);
				out.high = std::max(out.high, (float)top);
			}
	const int32_t base = (int32_t)out.low - BELOW;
	const shell::Flora::Soil soil = shell::Flora::soil(site);
	std::vector<shell::Quads::Quad> &quads = out.mesh.quads;
	for (int32_t z = -radius; z <= radius; z++)
		for (int32_t x = -radius; x <= radius; x++) {
			if (!inside(x, z))
				continue;
			const Column c = row.make(x, z, lay.steep);
			const float lx = x - 0.5f, hx = x + 0.5f, lz = z - 0.5f, hz = z + 0.5f, top = (float)c.top;
			quad(quads, { lx, top, lz }, { lx, top, hz }, { hx, top, hz }, { hx, top, lz }, { 0, 1, 0 }, flecked(c.rock ? ROCK : soil.top, x, z, c.top));
			// its sides, down to what's beside it (or the ground's foot, at the edge): soil a block under its top, rock below
			const int32_t step[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
			for (const auto &d : step) {
				const int32_t nx = x + d[0], nz = z + d[1];
				const int32_t to = inside(nx, nz) ? row.make(nx, nz, lay.steep).top : base;
				if (to >= c.top)
					continue;
				const v3f n((float)d[0], 0, (float)d[1]);
				for (int32_t y = c.top - 1; y >= to; y--) {
					const u32 rgb = !c.rock && y == c.top - 1 ? scaled(soil.soil, SIDE_DARK) : scaled(ROCK, SIDE_DARK * ROCK_DARK);
					// (a block's face on this side: its corners along the side, low then high)
					const float sx = d[0] ? (d[0] > 0 ? hx : lx) : 0, sz = d[1] ? (d[1] > 0 ? hz : lz) : 0;
					const v3f a = d[0] ? v3f(sx, (float)y, lz) : v3f(lx, (float)y, sz), b = d[0] ? v3f(sx, (float)y, hz) : v3f(hx, (float)y, sz);
					quad(quads, a, b, b + v3f(0, 1, 0), a + v3f(0, 1, 0), n, flecked(rgb, nx, nz, y));
				}
			}
		}
	return out;
}

namespace {

// A quad, its corners ordered so (c1 − c0) × (c3 − c0) points along its normal (as the game's plants are: drawn
// front where the normal points)
void quad(std::vector<shell::Quads::Quad> &out, v3f c0, v3f c1, v3f c2, v3f c3, v3f normal, u32 rgb)
{
	if ((c1 - c0).crossProduct(c3 - c0).dotProduct(normal) < 0)
		std::swap(c1, c3);
	shell::Quads::Quad q;
	q.corner[0] = c0;
	q.corner[1] = c1;
	q.corner[2] = c2;
	q.corner[3] = c3;
	q.normal = normal;
	for (video::SColor &c : q.colour)
		c = video::SColor(0xff000000u | rgb);
	out.push_back(q);
}

// A block's colour a little lighter or darker by where it is (as the wiki's ground is)
u32 flecked(u32 rgb, int32_t x, int32_t z, int32_t y)
{
	u32 h = (u32)x * 0x27d4eb2du ^ (u32)z * 0x165667b1u ^ (u32)y * 0x9e3779b1u;
	h = (h ^ (h >> 15)) * 0x2c1b3c6du;
	return scaled(rgb, 0.94f + ((h >> 8) & 255) / 255.f * 0.12f);
}

u32 scaled(u32 rgb, float k)
{
	u32 out = 0;
	for (int i = 2; i >= 0; i--)
		out = out << 8 | (u32)std::clamp(((rgb >> (8 * i)) & 255) * k, 0.f, 255.f);
	return out;
}

} // namespace

} // namespace lab::floragen::ground
