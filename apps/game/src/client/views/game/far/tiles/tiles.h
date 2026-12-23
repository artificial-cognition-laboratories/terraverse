// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/tiles/choice.h"
#include "src/client/views/game/far/tiles/eye.h"
#include "src/client/views/game/far/tiles/held.h"
#include "src/client/views/game/far/tiles/places.h"
#include "src/engine/build/make/surface/terrain.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include <memory>
#include <string>
#include <vector>

namespace terragen { class Step; }

namespace video { class IVideoDriver; }

namespace far {

class Grain;

class Palette;
class Workers;

/*
	A planet's land from afar: a quadtree of its regions' tiles (far/tiling.h) for
	an Eye, finer near it and coarser with distance, built on worker
	threads nearest first. A tile keeps drawing until what replaces it is
	ready, so refining never opens holes. Each tile's mesh is in true
	positions on the planet round its middle (BS units): whoever draws it
	places the middle.
*/
class Tiles
{
public:
	using Paint = Held::Paint; // whether its tiles may be repainted (tint())

	struct Opts {
		const planet::Atlas &atlas; // one body of the atlas's
		int body;
		const Horizon &horizon;
		const Palette &palette; // outlives the tiles: the workers read it
		// how many build them (the far view shares the machine with the game;
		// the Planetarium alone has most of it)
		unsigned threads;
		// takes each tile as it's installed, within install's budget (drawn
		// first, a body coming into view sent all its tiles in one frame,
		// 170 ms); none: a tile goes to the card when it's first drawn, and
		// its mesh is kept
		video::IVideoDriver *driver = nullptr;
		// a frame's time shared with the other Tiles drawn in it, its owner
		// starting each frame (none: one of its own, a frame an update)
		Budget *budget = nullptr;
		// whose tiles they are, as the debugger's Memory tab charts them
		// (the game's horizon, the Planetarium, the sky's bodies)
		std::string system = "Far view";
		Paint paint = Paint::Never;
		// with its own budget, the frame's it draws from too (a game's)
		frame::Budget *shared = nullptr;
		// each tile's land as boxes on the card for the GPU to stand (tiles/boxes.h), only its plants meshed (the far view's)
		bool boxes = false;
		// the grain its boxes wear (far/grain.h; none: their colours alone)
		const Grain *grain = nullptr;
		// with boxes: where their shapes go (batch/shapes.h), their plants in the driver's far arena (batch/crowns.h)
		Shapes *shapes = nullptr;
		// Whether the near world has all of a tile's land (far/tiles/mask.h): a level-0 tile there isn't built, what's
		// held stands in where the near world hasn't drawn yet (sprint 147: half the tiles built flying low were
		// these, hidden under the near world). None: every tile's built.
		std::function<bool(const TileKey &)> near;
		// Its planet's coarse levels made with whatever time the workers have, and kept (order::forehand: sprint 147,
		// the whole planet there to stand in from the first look anywhere), and what its code decides made once before
		// the first tile (Generator::bake: sprint 151): the game's own far view. (Not the Planetarium's: a drafted
		// code changes as its settings are dragged.)
		bool forehand = false;
		// What its held tiles may take, all of them (bytes): past it the least recently wanted go (Held::evict)
		size_t keep = (size_t)512 << 20;
	};
	explicit Tiles(const Opts &opts);

	static constexpr double RELIEF = far::RELIEF;

	// The threads a view may build with: a share of the machine's (0..1), at least one.
	static unsigned threadsFor(float share);
	~Tiles();

	const Tiling &tiling() const { return m_tiling; }

	// Once a frame: the tiles to draw for the eye (falling back to what's
	// ready), the rest asked of the workers, and a few finished ones taken
	// onto the GPU. Throws if building one failed.
	void update(const Eye &eye);

	using Drawn = far::Drawn;
	// What update() chose, ready to draw.
	std::vector<Drawn> drawn() const;
	// How much of based() is there: the share of the roots built (0..1).
	float basedShare() const;
	// With Eye::keep_fine: coarser tiles filling holes, to draw behind everything else:
	// each only the quarter over its child that isn't there (all of it stood
	// above or below the finer land round the hole: its own heights, coarser).
	std::vector<Drawn> behind() const;
	// Where nothing's drawn at all (the last update's): the backdrop, or the near world, shows there
	const std::vector<Key> &holes() const { return m_choice.holeKeys(); }
	// How many tiles update() wanted that aren't built yet: 0 once the eye's
	// view is complete.
	size_t pending() const { return m_choice.pending(); }
	// The coarse tiles still to make ahead (Opts::forehand)
	size_t aheadLeft() const;
	Held::Waste waste() const { return m_held.waste(); }
	// Whether every root is built: the coarse planet is all there.
	bool based() const;

	using Tint = Held::Tint;
	// The land recoloured by it (none: their own colours), a few tiles each
	// update (the drawn first) so no frame stalls; each as it's built.
	void tint(std::shared_ptr<const Tint> tint);
	// How many held tiles aren't in the tint's colours yet: 0 once it's swept over them.
	size_t unpainted() const;
	// Every tile let go of but the coarse ones (the whole body, cheap) and
	// those the last choosing wanted (what's on screen): a view put away keeps
	// what it would open on. The rest is built again (the disk cache) when wanted.
	void trim();

private:
	bool install(); // whether it took any

	const planet::Atlas m_atlas; // kept: the workers build from them
	const Horizon m_horizon;
	const Tiling m_tiling;
	std::vector<TileKey> m_ahead; // the coarse levels made ahead (Opts::forehand), coarsest first
	std::unique_ptr<Workers> m_workers;
	std::unique_ptr<terragen::Step> m_coarse; // the roots as they're built, till the coarse planet's all there (terragen/progress.h)
	TileStats m_stats; // what's done with the tiles, told to the trace
	std::unique_ptr<Budget> m_own; // when none's shared
	Budget &m_budget;
	Places m_places;
	Held m_held;
	Choice m_choice;
	bool m_changed = true; // a tile taken or let go since: choose again
	bool m_rechoose = false; // tiles dropped (tint()): what's drawn chosen again at the next update, before it's drawn
	u32 m_settling = 0; // frames changed but still, since last chosen (update)
};

} // namespace far
