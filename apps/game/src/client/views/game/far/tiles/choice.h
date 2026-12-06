// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/eye.h"
#include "src/client/views/game/far/tiles/held.h"
#include "src/client/views/game/far/tiles/workers.h"
#include <optional>
#include <utility>
#include <vector>

namespace far {

/*
	Which tiles an Eye sees: the quadtree walked from every root, each tile
	split while it's nearer than its cells should be drawn, what's held drawn
	and what isn't asked of the workers, nearest first, with coarser held
	tiles standing in for what's missing.
*/
class Choice
{
public:
	struct Opts
	{
		const Tiling &tiling;
		const Places &places;
		Held &held;
		double water_level; // the horizon's: where the sea is, a tile's distance measured over it
	};
	explicit Choice(Opts o);

	// The tiles to draw for the eye, and what to build for it, in order.
	std::vector<Workers::Job> choose(const Eye &eye);
	// Whether the eye's as it was when the tiles were last chosen (choosing
	// again would choose the same): to within a centimetre, looking the same way
	bool still(const Eye &eye) const;

	std::vector<Drawn> drawn() const;
	std::vector<Drawn> behind() const;
	const std::vector<Key> &keys() const { return m_draw; } // what's drawn, as keys
	size_t pending() const { return m_pending; }
	size_t holes() const { return m_holes; }
	size_t unready() const { return m_unready; }

private:
	// how far a tile is from the eye along the ground (blocks, less half its size)
	float distance(const TileKey &key, const Eye &eye) const;
	// whether any of a tile is within what the eye sees (Eye::look)
	bool seen(const TileKey &key, const Eye &eye) const;
	bool choose(const Key &key, const Eye &eye, std::vector<std::pair<float, Key>> &want);
	// Whether a tile `span` wide may stand in for `hole` (Eye::stand_in)
	bool fits(s32 span, const Key &hole, const Eye &eye) const;
	// a held tile ready to draw, or none
	const Held::Entry *ready(const Key &key) const;

	const Tiling &m_tiling;
	const Places &m_places;
	Held &m_held;
	const double m_water_level;
	std::vector<Key> m_draw;
	std::vector<std::pair<Key, s32>> m_behind; // a tile, and the child of it it stands in for
	std::vector<std::pair<float, Key>> m_ahead; // children of tiles near splitting, asked for after the rest (AHEAD)
	std::optional<Eye> m_chosen_for; // the eye the tiles were last chosen for
	size_t m_pending = 0;
	size_t m_holes = 0; // tiles with nothing built that may stand in (fits): the sky, or the near world, shows through
	size_t m_unready = 0; // stand-ins chosen with nothing yet to draw them with (quarter())
};

} // namespace far
