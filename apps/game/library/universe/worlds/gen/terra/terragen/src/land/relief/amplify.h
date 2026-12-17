// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/fixed/fixed.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"
#include "library/universe/worlds/gen/terra/terragen/src/spec/tuning.gen.h"
#include <array>
#include <cstdint>
#include <vector>

namespace terragen {

struct Grid;

/*
	The ground below the grid's cells, gullied as water and soil leave it
	(planning/sprint-116-land-by-the-book.md, phase 6): an erosion filter on
	the grid's smooth surface, after runevision's erosion filter and Phacelle
	noise (2025–26) and clayjohn's eroded terrain noise (2018), from their
	descriptions, not their code.

	Octaves from half a cell down to a hillside's length; in each, stripes
	run down the slope as it stands so far: each point of a jittered lattice
	(in three dimensions, so the sphere has no seam) sends a wave across the
	slope, the waves blended as a phasor (normalised: even amplitude, no
	beating), so the ground is grooved downhill. Each octave steers by the
	slope the ones before made, so small gullies bend into bigger ones and
	branch as drainage does.

	How deep: as stream power at its balance cuts, a drainage L across falls
	k_s · cell / L a block (k_s the grid's channel steepness, S·√A), so each
	octave adds about relief · k_s · cell, less for the smaller ones (fall),
	and never steeper than a hillside stands (critical: the tuning's gullies). Below a hillside's
	length nothing's gullied: soil creeps smooth faster than water cuts.

	A pure function of the place: the same on every machine, seamless.
*/
class Amplifier
{
public:
	struct Opts
	{
		const Grid &grid;
		int64_t radius;      // blocks
		int64_t cell_blocks; // blocks, fixed
		fix height;          // blocks per unit of elevation
		fix metre;           // blocks a metre
		uint32_t seed;
		tuning::Gullies tuning; // how deep, how fast each octave falls, how steep, how short
	};
	explicit Amplifier(const Opts &o);

	// A grid field at a place, smooth (C², and so its slope) between cells:
	// a Wendland kernel over the cells within REACH spacings
	fix smooth(const std::vector<fix> &field, const Place &p) const;
	// two fields at once, by the same weights (as each alone)
	std::array<fix, 2> smooth(const std::vector<fix> &a, const std::vector<fix> &b, const Place &p) const;
	// The grid's channel steepness (S·√A, A in cells) at a place, smooth
	fix steepness(const Place &p) const { return smooth(m_ks, p); }
	const std::vector<fix> &steepnesses() const { return m_ks; } // each cell's
	// What a column reads of the grid, smooth: its surface (elevation), its
	// channel steepness, and the surface's slope (blocks a block, fixed, along
	// the ground). Read between the nodes of a lattice about FIELD_STEP blocks
	// apart on the cube round the sphere, each node exact (smooth()) and kept
	// by the thread that read it: the kernel's worked out once a few hundred
	// columns, not six times each (sprint 141, phase 6; amplify_field.cpp)
	struct Field
	{
		fix base = 0, ks = 0;
		std::array<int64_t, 3> slope{};
	};
	// (`width`: the blocks (fixed) a read stands for; wider than the lattice,
	// its nodes would each be worked out for one read: then exactly)
	// (and wider than the coarsest gully, there are none to show: no slope)
	Field field(const Place &p, int64_t width = 0) const;
	// the widest gullies' lattice (blocks, fixed; 0 none): a read wider shows none
	int64_t coarsest() const { return m_octaves.empty() ? 0 : m_octaves.front() << FRAC; }
	static constexpr int64_t FIELD_STEP = 16; // blocks, at a face's middle
	// Read wider than FIELD_STEP (a far tile's cells), from a lattice this much sparser: the field is smooth at the
	// grid's cells (a kilometre and more), and read exactly at every far cell it was most of a coarse column's cost
	// (sprint 147). Never for the world's own blocks (width 1). No coarser than a quarter of the grid's cells:
	// on a small planet (cells ~36 blocks apart) a 256-block lattice missed the field, and its nodes found no cell
	// within the smooth kernel's reach. Where that leaves it no wider than FIELD_STEP there's none: exact.
	static constexpr int64_t FIELD_STEP_WIDE = 256;
	// The relief at a place over the grid's smooth surface, blocks (fixed),
	// from its field there (`below`: only the octaves finer than this, blocks; 0 all)
	int64_t relief(const Place &p, const Field &f, int64_t below = 0) const;

private:
	enum class Slope { Read, Skip };
	Field exact(const Place &p, Slope slope = Slope::Read) const; // a lattice node's
	const Grid &m_grid;
	int64_t m_radius;      // blocks
	int64_t m_cell_blocks; // blocks, fixed
	fix m_height;          // blocks per unit of elevation
	uint32_t m_seed;
	tuning::Gullies m_tuning;
	std::vector<fix> m_ks; // each cell's channel steepness (S·√A, A in cells)
	std::vector<int64_t> m_octaves; // the lattices' spacings, blocks, coarsest first
	uint64_t m_owner;               // its own, of every Amplifier: what threads keep its nodes by
	int64_t m_nodes;                // the field's lattice: nodes along a face of the cube
	int64_t m_step_wide;            // the wide lattice's step, blocks: FIELD_STEP_WIDE, or less on a small planet
	int64_t m_nodes_wide;           // its nodes along a face (0: none, wide reads are exact)
};

} // namespace terragen
