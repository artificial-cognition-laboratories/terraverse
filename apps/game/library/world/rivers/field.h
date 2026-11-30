// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <unordered_map>

namespace terragen { class World; struct Ground; struct Place; }

/*
	A river's surface as a field (planning/sprint-134-river-field.md). What a
	column of a river or a stream is generated at (terragen's Ground::surface,
	unrounded), and the weather's rise on it, blended down the river: a grid
	river's between its run's cell and its receiver by how far down the run it
	is, a stream's between the grid cells round it. So a river rises alike all
	down a reach, meets its tributaries at a confluence (every run into a cell
	ends where that cell's own run starts) and never steps at a map block's
	edge. Nothing stores a level per node: the map's held water says only
	that it's a river's, and its height is read here.
*/
namespace rivers {

class Network;

// A grid cell's weather on the water through it: blocks its run's surface
// stands over (+) or under (−) as generated, and a stream's in it. Held
// within its brim (TEMP 2026-11-30: a flood's the river's surface over its
// floodplain, next sprint; until then the surface tops out at its banks' lip: Base::brim).
struct Rise
{
	float run = 0, stream = 0;
	bool operator==(const Rise &o) const { return run == o.run && stream == o.stream; }
};
// From the network now: `width` is the cell's run's (blocks; 0: it has none drawn)
Rise riseOf(const Network &net, int32_t cell, double width);

// What a column's surface is made of: as generated, and the cells whose rises it's blended from
struct Base
{
	double surface = 0;                 // blocks over the sea (the map adds its water level)
	std::array<int32_t, 3> cells{ -1, -1, -1 };
	std::array<float, 3> weights{};
	bool stream = false;                // a stream's: its cells' stream rises, not their runs'
	double brim = 0;                    // blocks it may rise before it tops its banks
};
// A column's base, from its ground; none where it has no river's surface
std::optional<Base> baseOf(const terragen::World &world, const terragen::Ground &ground, const terragen::Place &at);

// The rises the field's read with: a cell's, or none (not sent yet, no weather: as generated)
using RiseOf = std::function<std::optional<Rise>(int32_t cell)>;

// Its surface now, blocks over the sea
double surfaceOf(const Base &base, const RiseOf &rise);

/*
	The field over a map: each column's base worked out once (a terragen
	ground each, so not per frame) and kept. Thread-safe: the client's
	drawing reads it from its workers.
*/
class Field
{
public:
	// A map column's base, its surface already in the map's blocks (its water level added); none: no river there
	using Column = std::function<std::optional<Base>(int32_t x, int32_t z)>;
	struct Opts
	{
		Column column;
		size_t most = 1 << 20; // columns kept before they're all let go
	};
	explicit Field(Opts o);

	// The surface over a map column now, in the map's sixteenths; none: no river's there
	std::optional<float> at(int32_t x, int32_t z, const RiseOf &rise) const;
	// The column's base, as kept (worked out now if it isn't: a terragen ground, dear)
	std::optional<Base> base(int32_t x, int32_t z) const;
	// ... only if it's kept already: none (the outer) when it isn't yet
	std::optional<std::optional<Base>> kept(int32_t x, int32_t z) const;
	// Its surface from a kept base, as at()
	static float sixteenths(const Base &base, const RiseOf &rise) { return (float)(surfaceOf(base, rise) * 16); }

private:
	Opts m_opts;
	mutable std::mutex m_lock;
	mutable std::unordered_map<int64_t, std::optional<Base>> m_bases;
};

} // namespace rivers
