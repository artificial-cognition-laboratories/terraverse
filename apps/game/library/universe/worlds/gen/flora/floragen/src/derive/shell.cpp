// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/derive/shell.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"
#include <algorithm>
#include <tuple>
#include <climits>
#include <stdexcept>
#include <unordered_map>

namespace flora::mesh::shell {

namespace {

// A plant's cells in a box (padded by PAD, so the outside goes round it): what each cell is, and the bone it rides.
struct Dense
{
	static constexpr int32_t PAD = 2;
	static constexpr uint8_t EMPTY = 0xFF;
	Cell low{}, dims{};
	std::vector<uint8_t> part; // a Part, or EMPTY
	std::vector<int16_t> bone;

	size_t index(int32_t x, int32_t y, int32_t z) const { return ((size_t)z * dims[1] + y) * dims[0] + x; }
	bool in(int32_t x, int32_t y, int32_t z) const { return x >= 0 && y >= 0 && z >= 0 && x < dims[0] && y < dims[1] && z < dims[2]; }
	bool solid(int32_t x, int32_t y, int32_t z) const { return in(x, y, z) && part[index(x, y, z)] != EMPTY; }
};

std::pair<Cell, Cell> bounds(const Cells &cells);
Dense denseOf(const Laid &laid);
void fill(Dense &d, int32_t probe);
std::vector<Quad> merged(const Dense &d, const Laid &laid);
std::vector<Quad> sparse(const Laid &laid);
int32_t keyOf(const Laid &laid, Cell at, Part part, int32_t bone);
Quad quadOf(const Laid &laid, int a, int s, int32_t plane, int32_t u0, int32_t v0, int32_t w, int32_t h, int32_t key);

// Cells in a plant's box past which it isn't filled, only merged from its own cells: a big crown at sixteenths is a
// box of millions, nearly all air, and walking it all was a fifth of the game's time (sprint 131's profile)
constexpr size_t DENSE_MOST = 1 << 20;
const uint32_t FLECKS = 3;    // a cell's flecks: darker, as it is, lighter
const int32_t STREAK = 4;     // cells: bark's flecks run this far up the stem, so it's furrowed
const uint32_t FLECK_SEED = 0x464c4543; // "FLEC"
// A face's key: its part, its bone (bits 8 on) and its fleck (bits 26 on); faces merge where their keys agree
const int32_t BONE_SHIFT = 8, BONE_MASK = 0x3FFFF, FLECK_SHIFT = 26;

} // namespace

std::vector<Quad> faces(const Laid &laid, Fill how)
{
	if (laid.cells.empty())
		return {};
	const auto [lo, hi] = bounds(laid.cells);
	size_t volume = 1;
	for (int a = 0; a < 3; a++)
		volume *= (size_t)(hi[a] - lo[a] + 1 + 2 * Dense::PAD);
	if (volume > DENSE_MOST)
		return sparse(laid);
	Dense d = denseOf(laid);
	// (the outside's found by what fits through: a cell, or two across to close the cracks)
	fill(d, how == Fill::Gaps ? 2 : 1);
	return merged(d, laid);
}

namespace {

std::pair<Cell, Cell> bounds(const Cells &cells)
{
	Cell lo{ INT32_MAX, INT32_MAX, INT32_MAX }, hi{ INT32_MIN, INT32_MIN, INT32_MIN };
	cells.each([&](const Cell &c, Part) {
		for (int a = 0; a < 3; a++) {
			lo[a] = std::min(lo[a], c[a]);
			hi[a] = std::max(hi[a], c[a]);
		}
	});
	return { lo, hi };
}

Dense denseOf(const Laid &laid)
{
	const auto [lo, hi] = bounds(laid.cells);
	Dense d;
	for (int a = 0; a < 3; a++) {
		d.low[a] = lo[a] - Dense::PAD;
		d.dims[a] = hi[a] - lo[a] + 1 + 2 * Dense::PAD;
	}
	const size_t n = (size_t)d.dims[0] * d.dims[1] * d.dims[2];
	d.part.assign(n, Dense::EMPTY);
	d.bone.assign(n, -1);
	laid.cells.each([&](const Cell &c, Part part) {
		const size_t i = d.index(c[0] - d.low[0], c[1] - d.low[1], c[2] - d.low[2]);
		d.part[i] = (uint8_t)part;
		const int32_t *rides = laid.riding.find(c);
		const int32_t bone = rides ? *rides : -1;
		if (bone > INT16_MAX)
			throw std::runtime_error("flora shell: a plant of more beams than a bone index holds");
		d.bone[i] = (int16_t)bone;
	});
	return d;
}

// Every empty cell the outside can't reach becomes its nearest laid cell's part (and bone). The outside is what a
// `probe` cells across can reach from the box's corner, cell by cell. On flat indices throughout: a crown at sixteenths
// is millions of cells.
void fill(Dense &d, int32_t probe)
{
	const size_t n = d.part.size();
	const int64_t sx = 1, sy = d.dims[0], sz = (int64_t)d.dims[0] * d.dims[1];
	// whether a probe fits with its low corner at a cell: empty there, and (two across) at its +x, +y, +z neighbours
	std::vector<uint8_t> fits(n, 0);
	for (int32_t z = 0; z + probe <= d.dims[2]; z++)
		for (int32_t y = 0; y + probe <= d.dims[1]; y++)
			for (int32_t x = 0; x + probe <= d.dims[0]; x++) {
				bool ok = true;
				for (int32_t k = 0; k < probe && ok; k++)
					for (int32_t j = 0; j < probe && ok; j++)
						for (int32_t i = 0; i < probe && ok; i++)
							ok = d.part[d.index(x + i, y + j, z + k)] == Dense::EMPTY;
				fits[d.index(x, y, z)] = ok;
			}
	// (a cell on the box's edge never steps out of it: its neighbour that way is skipped)
	const auto step = [&](size_t i, int s, size_t &to) {
		const int32_t x = (int32_t)(i % d.dims[0]), y = (int32_t)(i / d.dims[0] % d.dims[1]), z = (int32_t)(i / sz);
		static const int32_t STEPS[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
		if (!d.in(x + STEPS[s][0], y + STEPS[s][1], z + STEPS[s][2]))
			return false;
		to = (size_t)((int64_t)i + STEPS[s][0] * sx + STEPS[s][1] * sy + STEPS[s][2] * sz);
		return true;
	};
	std::vector<uint8_t> outside(n, 0), reached(n, 0);
	std::vector<uint32_t> next{ 0 };
	reached[0] = 1;
	for (size_t head = 0; head < next.size(); head++) {
		const size_t c = next[head];
		for (int32_t k = 0; k < probe; k++)
			for (int32_t j = 0; j < probe; j++)
				for (int32_t i = 0; i < probe; i++)
					outside[c + i * sx + j * sy + k * sz] = 1;
		for (int s = 0; s < 6; s++) {
			size_t to;
			if (step(c, s, to) && !reached[to] && fits[to]) {
				reached[to] = 1;
				next.push_back((uint32_t)to);
			}
		}
	}
	// what's left is filled, from the laid cells outward: each takes its neighbour's part and bone
	next.clear();
	for (size_t i = 0; i < n; i++)
		if (d.part[i] != Dense::EMPTY)
			next.push_back((uint32_t)i);
	for (size_t head = 0; head < next.size(); head++) {
		const size_t c = next[head];
		for (int s = 0; s < 6; s++) {
			size_t to;
			if (!step(c, s, to) || outside[to] || d.part[to] != Dense::EMPTY)
				continue;
			d.part[to] = d.part[c];
			d.bone[to] = d.bone[c];
			next.push_back((uint32_t)to);
		}
	}
}

// The outside's faces, each plane's merged into rectangles of one part and bone (greedy: along u, then down v).
std::vector<Quad> merged(const Dense &d, const Laid &laid)
{
	std::vector<Quad> out;
	std::vector<int32_t> mask;
	for (int a = 0; a < 3; a++)
		for (const int s : { 1, -1 }) {
			const int u = (a + 1) % 3, v = (a + 2) % 3;
			mask.assign((size_t)d.dims[u] * d.dims[v], -1);
			for (int32_t t = 0; t < d.dims[a]; t++) {
				// this slice's faces toward s: a key each (part and bone), −1 none
				for (int32_t j = 0; j < d.dims[v]; j++)
					for (int32_t i = 0; i < d.dims[u]; i++) {
						Cell c{};
						c[a] = t;
						c[u] = i;
						c[v] = j;
						Cell n = c;
						n[a] += s;
						int32_t key = -1;
						if (d.solid(c[0], c[1], c[2]) && !d.solid(n[0], n[1], n[2])) {
							const size_t at = d.index(c[0], c[1], c[2]);
							key = keyOf(laid, { c[0] + d.low[0], c[1] + d.low[1], c[2] + d.low[2] }, (Part)d.part[at], d.bone[at]);
						}
						mask[(size_t)j * d.dims[u] + i] = key;
					}
				for (int32_t j = 0; j < d.dims[v]; j++)
					for (int32_t i = 0; i < d.dims[u];) {
						const int32_t key = mask[(size_t)j * d.dims[u] + i];
						if (key < 0) {
							i++;
							continue;
						}
						int32_t w = 1, h = 1;
						while (i + w < d.dims[u] && mask[(size_t)j * d.dims[u] + i + w] == key)
							w++;
						for (bool grows = true; grows && j + h < d.dims[v]; h += grows) {
							for (int32_t k = 0; k < w && grows; k++)
								grows = mask[(size_t)(j + h) * d.dims[u] + i + k] == key;
						}
						for (int32_t y = 0; y < h; y++)
							std::fill_n(mask.begin() + (size_t)(j + y) * d.dims[u] + i, w, -1);
						out.push_back(quadOf(laid, a, s, d.low[a] + t, d.low[u] + i, d.low[v] + j, w, h, key));
						i += w;
					}
			}
		}
	return out;
}

// The faces of a plant's own cells, nothing filled: each plane's gathered (by axis, side and depth), then merged on
// that plane's own box, as merged() does.
std::vector<Quad> sparse(const Laid &laid)
{
	const auto keyed = [&](const Cell &c, Part part) {
		const int32_t *rides = laid.riding.find(c);
		const int32_t bone = rides ? *rides : -1;
		if (bone > INT16_MAX)
			throw std::runtime_error("flora shell: a plant of more beams than a bone index holds");
		return keyOf(laid, c, part, bone);
	};
	struct Face
	{
		int32_t u, v, key;
	};
	// by plane: axis, side (0 +, 1 −) and the cell layer it's on (hashed, then walked in that order: the same each time)
	using Plane = std::tuple<int, int, int32_t>;
	struct PlaneHash
	{
		size_t operator()(const Plane &p) const
		{
			return ((size_t)std::get<0>(p) * 2 + std::get<1>(p)) * 0x9E3779B97F4A7C15ull ^ (size_t)(uint32_t)std::get<2>(p);
		}
	};
	std::unordered_map<Plane, std::vector<Face>, PlaneHash> planes;
	laid.cells.each([&](const Cell &c, Part part) {
		for (int a = 0; a < 3; a++)
			for (const int s : { 1, -1 }) {
				Cell n = c;
				n[a] += s;
				if (laid.cells.count(n))
					continue;
				const int u = (a + 1) % 3, v = (a + 2) % 3;
				planes[{ a, s > 0 ? 0 : 1, c[a] }].push_back({ c[u], c[v], keyed(c, part) });
			}
	});
	std::vector<Plane> order;
	order.reserve(planes.size());
	for (const auto &[at, faces] : planes)
		order.push_back(at);
	std::sort(order.begin(), order.end());
	std::vector<Quad> out;
	std::vector<int32_t> mask;
	for (const Plane &at : order) {
		const std::vector<Face> &faces = planes.at(at);
		const auto [a, side, t] = at;
		int32_t u0 = faces[0].u, u1 = u0, v0 = faces[0].v, v1 = v0;
		for (const Face &f : faces) {
			u0 = std::min(u0, f.u);
			u1 = std::max(u1, f.u);
			v0 = std::min(v0, f.v);
			v1 = std::max(v1, f.v);
		}
		const int32_t W = u1 - u0 + 1, H = v1 - v0 + 1;
		mask.assign((size_t)W * H, -1);
		for (const Face &f : faces)
			mask[(size_t)(f.v - v0) * W + (f.u - u0)] = f.key;
		for (int32_t j = 0; j < H; j++)
			for (int32_t i = 0; i < W;) {
				const int32_t key = mask[(size_t)j * W + i];
				if (key < 0) {
					i++;
					continue;
				}
				int32_t w = 1, h = 1;
				while (i + w < W && mask[(size_t)j * W + i + w] == key)
					w++;
				for (bool grows = true; grows && j + h < H; h += grows)
					for (int32_t k = 0; k < w && grows; k++)
						grows = mask[(size_t)(j + h) * W + i + k] == key;
				for (int32_t y = 0; y < h; y++)
					std::fill_n(mask.begin() + (size_t)(j + y) * W + i, w, -1);
				out.push_back(quadOf(laid, a, side == 0 ? 1 : -1, t, u0 + i, v0 + j, w, h, key));
				i += w;
			}
	}
	return out;
}

// A face's rectangle as a quad, in blocks: on cell layer `plane` of axis `a` facing `s`, from cell (u0, v0) of the
// plane's other axes, w by h cells; its part and bone from `key`.
Quad quadOf(const Laid &laid, int a, int s, int32_t plane, int32_t u0, int32_t v0, int32_t w, int32_t h, int32_t key)
{
	const int u = (a + 1) % 3, v = (a + 2) % 3;
	const float at = laid.origin[a] + (float)(plane + (s > 0 ? 1 : 0)) * laid.size;
	const float lu = laid.origin[u] + (float)u0 * laid.size, hu = lu + w * laid.size;
	const float lv = laid.origin[v] + (float)v0 * laid.size, hv = lv + h * laid.size;
	const float us[4] = { lu, hu, hu, lu }, vs[4] = { lv, lv, hv, hv };
	Quad q;
	for (int k = 0; k < 4; k++) {
		// (counter-clockwise from outside: u then v faces +a; the other way, −a)
		const int kk = s > 0 ? k : 3 - k;
		q.corner[k][a] = at;
		q.corner[k][u] = us[kk];
		q.corner[k][v] = vs[kk];
	}
	q.normal = { 0, 0, 0 };
	q.normal[a] = (float)s;
	q.part = (Part)(key & 0xFF);
	q.bone = ((key >> BONE_SHIFT) & BONE_MASK) - 1;
	q.fleck = (uint8_t)(key >> FLECK_SHIFT);
	return q;
}

// A face's key, of its cell `at` (where it is in the plant's own cells): its part, bone and fleck. A fleck's a hash of
// where the cell is; bark's taken a STREAK of cells up at a time, so a stem's furrowed up its length.
int32_t keyOf(const Laid &laid, Cell at, Part part, int32_t bone)
{
	int32_t fleck = 1;
	if (laid.flecked) {
		const int32_t y = info(part).tone == Tone::Bark ? (at[1] >= 0 ? at[1] / STREAK : (at[1] - STREAK + 1) / STREAK) : at[1];
		fleck = (int32_t)(hash3(at[0], y, at[2], FLECK_SEED) % FLECKS);
	}
	return (int32_t)part | (bone + 1) << BONE_SHIFT | fleck << FLECK_SHIFT;
}

} // namespace

} // namespace flora::mesh::shell
