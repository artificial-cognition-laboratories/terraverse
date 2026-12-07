// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/eye.h"
#include "src/client/views/game/far/tiles/held.h"
#include "src/client/views/game/far/tiles/workers.h"
#include <optional>
#include <utility>
#include <functional>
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
		// Whether the near world has all of a tile's land (far/tiles/mask.h): a level-0 tile there isn't built, what's
		// held stands in where the near world hasn't drawn yet (sprint 147: half the tiles built flying low were
		// these, hidden under the near world). None: every tile's built.
		std::function<bool(const TileKey &)> near;
		// Whether its tiles' land is drawn as boxes (Tiles::Opts::boxes): a stand-in's then clipped to its hole
		// exactly; else it stands in over the whole of each quarter with a hole (its mesh's quarters)
		bool boxes = false;
		// The coarsest levels made ahead and kept from here up (Tiles::Opts::forehand): a tile's ancestor there is
		// read to stand in for it (order::of)
		s32 kept_from = INT32_MAX;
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
	// Where they are: each tile nothing's drawn over (the last choosing's)
	const std::vector<Key> &holeKeys() const { return m_hole_keys; }
	size_t unready() const { return m_unready; }

private:
	// how far a tile is from the eye along the ground (blocks, less half its size)
	float distance(const TileKey &key, const Eye &eye) const { return distance(m_places.of(Key(key)), eye); }
	float distance(const Places::Place &at, const Eye &eye) const;
	// whether any of a tile is within what the eye sees (Eye::look)
	// How much of a tile the eye sees: none, some, or all of it (and so all of each tile under it: a child's land lies
	// within its parent's ball)
	enum class Sight : u8 { None, Some, All };
	bool seen(const TileKey &key, const Eye &eye) const { return sight(m_places.of(Key(key)), eye) != Sight::None; }
	Sight sight(const Places::Place &place, const Eye &eye) const;
	// What every tile's distance and sight are weighed by, worked out once a choosing (choose(eye)): a place on the
	// planet's sea, and the eye lifted to its altitude, as multiples of a place (each tile worked them out, 2 400 a
	// frame flying; sprint 147)
	struct Scale
	{
		double sea = 1, up = 1;
	};
	Scale m_scale;
	// `was`: how much of its parent the eye sees (all: so is all of it, and no tile under it is weighed for sight again)
	bool choose(const Key &key, const Eye &eye, std::vector<std::pair<float, Key>> &want, Sight was = Sight::Some);
	// Which quarter of `key` a finer tile under it lies in (TileKey's child order)
	static s32 quarterOf(const Key &key, const Key &under);
	// a held tile ready to draw, or none
	const Held::Entry *ready(const Key &key) const;

	const Tiling &m_tiling;
	const Places &m_places;
	Held &m_held;
	const double m_water_level;
	const std::function<bool(const TileKey &)> m_near;
	std::vector<Key> m_draw;
	// A tile, and the tile under it it stands in over: the finest missing, so drawn only there (the shader clips it:
	// tiles/boxes.h), however coarse it is (sprint 148: refused near the eye, a whole quarter's coarse heights stood
	// against the sky, and flying fast the hole stayed empty)
	std::vector<std::pair<Key, Key>> m_behind;
	// Tiles nothing's drawn over yet, as the walk finds them (the finest: a tile with nothing at all drawn under it
	// stands for its own): a built tile over them takes them as its stand-ins
	std::vector<Key> m_missing;
	std::set<Key> m_sketches; // what's asked for only as a sketch, this choosing (Generator::sketch)
	const bool m_boxes;
	const s32 m_kept_from;
	std::vector<std::pair<float, Key>> m_ahead; // children of tiles near splitting, asked for after the rest (AHEAD)
	std::optional<Eye> m_chosen_for; // the eye the tiles were last chosen for
	size_t m_pending = 0;
	size_t m_holes = 0; // tiles with nothing built that may stand in (fits): the sky, or the near world, shows through
	std::vector<Key> m_hole_keys;
	size_t m_unready = 0; // stand-ins chosen with nothing yet to draw them with (quarter())
};

} // namespace far
