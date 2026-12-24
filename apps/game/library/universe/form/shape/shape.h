// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_aabb3d.h"
#include "library/platform/base/irr_v3d.h"
#include <array>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

/*
	Shape: which sixteenths of a node its material fills (sprint 44). A
	node is the world's unit; a shape is how much of it is there, cut to a
	sixteenth each way. A node with no shape is whole.

	Held by quarters (sprint 202): what's built is cut by quarters, so most
	shapes are a 4 × 4 × 4 mask, 64 bits. A shape cut finer (snow melting,
	a shovel's scoop) keeps every sixteenth, shared between copies until one
	changes. Either way it's read the same; it's kept and sent as quarters
	whenever it's whole quarters, whatever it was made by.
*/
namespace shape {

constexpr int STEPS = 16; // a node's sixteenths each way
constexpr int CELLS = STEPS * STEPS * STEPS;
constexpr int QUARTER = 4; // a quarter's sixteenths
constexpr int QUARTERS = STEPS / QUARTER; // a node's quarters each way

class Shape
{
public:
	static Shape whole();
	// Quarter (x, y, z) of a node (each 0..3) filled is bit (y * 4 + z) * 4 + x of `quarters`.
	static Shape ofQuarters(uint64_t quarters);

	bool has(v3s16 c) const
	{
		if (m_fine)
			return (*m_fine)[index(c) / 64] >> (index(c) % 64) & 1;
		return m_quarters >> quarter(c) & 1;
	}
	void set(v3s16 c, bool filled)
	{
		if (!m_fine && (m_quarters >> quarter(c) & 1) == filled)
			return; // (so already: it stays quarters)
		const uint64_t bit = uint64_t(1) << (index(c) % 64);
		uint64_t &w = sixteenths()[index(c) / 64];
		w = filled ? w | bit : w & ~bit;
	}
	// A run along x at (y, z) all at once: bit x of `row` is sixteenth x.
	void setRow(int y, int z, uint16_t row)
	{
		if (!m_fine && this->row(y, z) == row)
			return;
		const size_t at = (size_t(y) * STEPS + z) * STEPS;
		uint64_t &w = sixteenths()[at / 64];
		w = (w & ~(uint64_t(0xFFFF) << (at % 64))) | uint64_t(row) << (at % 64);
	}
	// The run along x at (y, z): bit x is sixteenth x (setRow's other half).
	uint16_t row(int y, int z) const
	{
		if (m_fine) {
			const size_t at = (size_t(y) * STEPS + z) * STEPS;
			return uint16_t((*m_fine)[at / 64] >> (at % 64));
		}
		return spread(unsigned(m_quarters >> ((y / QUARTER * QUARTERS + z / QUARTER) * QUARTERS)) & 0xF);
	}
	bool empty() const;
	// (inline: the wiki check builds melt.cpp without the engine's shape.cpp)
	size_t count() const
	{
		if (!m_fine)
			return (size_t)__builtin_popcountll(m_quarters) * QUARTER * QUARTER * QUARTER;
		size_t n = 0;
		for (const uint64_t w : *m_fine)
			n += (size_t)__builtin_popcountll(w);
		return n;
	}
	bool isWhole() const;
	// At least half of it is there.
	bool half() const { return count() * 2 >= CELLS; }
	bool operator==(const Shape &o) const;

	// Its quarters (as ofQuarters takes them), if every quarter of it is all filled or all open.
	std::optional<uint64_t> quarters() const;
	// The same shape, held as quarters if it's whole quarters: as it's kept (Shapes::set).
	Shape settled() const;
	// Whether it keeps every sixteenth (it's cut finer than quarters, or was and isn't settled).
	bool finer() const { return m_fine != nullptr; }

	// What it fills: boxes in node coordinates (from its centre, BS), each
	// a run along x, merged along z where runs match.
	void boxes(std::vector<aabb3f> &out) const;

	// As quarters, 9 bytes, when it's whole quarters; else every sixteenth, 513 (map format 37, protocol 59).
	void serialize(std::ostream &os) const;
	static Shape deSerialize(std::istream &is);
	// Every sixteenth, 512 bytes, as map formats 30 to 36 kept it.
	void serializeFine(std::ostream &os) const;
	static Shape deSerializeFine(std::istream &is);

	// A sixteenth's coordinates in range (0..STEPS-1 each way).
	static bool inside(v3s16 c)
	{
		return c.X >= 0 && c.Y >= 0 && c.Z >= 0 && c.X < STEPS && c.Y < STEPS && c.Z < STEPS;
	}

private:
	using Fine = std::array<uint64_t, CELLS / 64>;
	static size_t index(v3s16 c) { return (size_t(c.Y) * STEPS + c.Z) * STEPS + c.X; }
	static size_t quarter(v3s16 c) { return (size_t(c.Y / QUARTER) * QUARTERS + c.Z / QUARTER) * QUARTERS + c.X / QUARTER; }
	// A row's four quarter bits as its sixteen: each bit four of them.
	static uint16_t spread(unsigned nibble)
	{
		return uint16_t((nibble & 1 ? 0x000F : 0) | (nibble & 2 ? 0x00F0 : 0) | (nibble & 4 ? 0x0F00 : 0) | (nibble & 8 ? 0xF000 : 0));
	}
	// Every sixteenth, its own to change: made from its quarters the first time, copied if a copy shares it.
	Fine &sixteenths()
	{
		if (!m_fine) {
			Fine words{};
			for (int y = 0; y < STEPS; y++)
				for (int z = 0; z < STEPS; z++) {
					const size_t at = (size_t(y) * STEPS + z) * STEPS;
					words[at / 64] |= uint64_t(row(y, z)) << (at % 64);
				}
			m_fine = std::make_shared<Fine>(words);
		} else if (m_fine.use_count() > 1) {
			m_fine = std::make_shared<Fine>(*m_fine);
		}
		return *m_fine;
	}

	uint64_t m_quarters = 0;      // what it fills, by quarters, while it has no finer part (m_fine null)
	std::shared_ptr<Fine> m_fine; // every sixteenth, once it's cut finer: shared by copies until one changes
};

/*
	What's left of `now` (none: whole) as a thing melts from outside in, or
	freezes back, at `cells` sixteenths. `exposed`: which faces it meets the open
	by, a bit each (+x −x +y −y +z −z). What's nearest them goes first, and most
	at the corners, where more than one is near. Goes on from `now`, as those
	faces change. At least one's left, in one piece: a bit cut off goes with what's
	melting, so it can be a little under `cells`.
*/
Shape melted(const Shape *now, int cells, unsigned exposed, bool melting);

/*
	A map block's cut nodes, by position in the block. Whoever changes a
	node's content drops its shape (Map::setNode, MapBlock::copyFrom); a
	whole shape is only kept when asked (keep: ground frozen as it stood,
	which smoothing would otherwise reshape).
*/
class Shapes
{
public:
	// A block's cut nodes, by key (nodeOf): shared, so a mesh thread can hold what it reads while the block changes
	using Map = std::unordered_map<u16, Shape>;

	const Shape *get(v3s16 rel) const;
	// Keeps `s` for the node at rel; a whole one drops it.
	void set(v3s16 rel, const Shape &s);
	// Keeps `s` as it is, whole too (Map::keepShape)
	void keep(v3s16 rel, const Shape &s) { own()[key(rel)] = s.settled(); }
	void erase(v3s16 rel) { own().erase(key(rel)); }
	bool empty() const { return m_shapes->empty(); }

	// Every cut node: (position in the block, shape).
	template <class F>
	void each(const F &f) const
	{
		for (const auto &[k, s] : *m_shapes)
			f(unkey(k), s);
	}
	// As they are now, held (never changed: a change after is made on a copy). Taken on the thread that changes the
	// block; read on any. Copying every shape of 45 blocks a mesh on the main thread held meshing back (sprint 131).
	std::shared_ptr<const Map> held() const { return m_shapes; }
	// A key's node, in the block, and a node's key
	static v3s16 nodeOf(u16 k) { return unkey(k); }
	static u16 keyOf(v3s16 rel) { return key(rel); }

	// Map format `version`'s (30 to 36: each shape every sixteenth; 37: as quarters when it's whole quarters).
	void serialize(std::ostream &os, u8 version) const;
	void deSerialize(std::istream &is, u8 version);

private:
	static u16 key(v3s16 rel);
	static v3s16 unkey(u16 k);

	// To change: its own, copied first if anyone holds it
	Map &own();

	std::shared_ptr<Map> m_shapes = std::make_shared<Map>();
};

// One sixteenth of the world: a node, and the sixteenth in it.
struct Sixteenth
{
	v3s16 node;
	v3s16 cell;
};

/*
	The sixteenth a ray hit at `point` (world coordinates, BS) on a face
	with outward normal `normal`: the one just inside, counted from `node`
	(the node whose box was hit) and in whichever node it lies (smoothed
	ground rises into the cell above its own).
*/
Sixteenth hit(v3s16 node, v3f point, v3s16 normal);
// The sixteenth one step across `dir` (a unit step) from s: into the next
// node past its side.
Sixteenth beside(Sixteenth s, v3s16 dir);
// Its box, in its node's coordinates (from the centre, BS).
aabb3f box(v3s16 cell);

} // namespace shape
