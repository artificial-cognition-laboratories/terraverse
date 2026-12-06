// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/mesh.h"
#include "src/client/views/game/far/tiles/boxes.h"
#include "src/client/views/game/far/tiles/budget.h"
#include "src/client/views/game/far/tiles/key.h"
#include "src/client/views/game/far/tiles/places.h"
#include "src/client/views/game/far/tiles/stats.h"
#include "src/client/views/game/far/tiles/workers.h"
#include "irr_ptr.h"
#include <CMeshBuffer.h>
#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace video { class IVideoDriver; }

namespace far {

class Grain;


// A tile chosen, ready to draw.
struct Drawn
{
	TileKey key;
	Tiling::Vec middle; // where its mesh is from, on the planet
	const std::vector<irr_ptr<TileBuffer>> &parts;
	// behind(): the quarter of it (a child's key) it stands in over; else none
	std::optional<TileKey> hole = std::nullopt;
	const Boxes *boxes = nullptr; // its land as the GPU draws it, if it's held so (Held::Opts::boxes)
};

/*
	The tiles built and held, on the card: each taken from the workers into
	buffers, painted, uploaded, and let go of again (over the memory budget, or
	the driver let it go). What they cost, to the debugger's Memory tab.
*/
class Held
{
public:
	// Whether its tiles may be repainted (tint()): a Planetarium overlay
	// recolours them. Each tile's mesh is let go of once it's on the card
	// (land/resident.h); Tinted keeps its coarse ones' (KEEP_COARSE), to
	// repaint in place, and a tint drops the rest to be built again painted.
	// Never: tint() throws.
	enum class Paint : u8 { Never, Tinted };

	// A layer over the land: the colour a vertex is drawn, from its own and
	// where it is (blocks from the planet's centre). Its alpha is kept: it
	// marks a skirt (far/mesh.cpp), the land itself is opaque.
	using Tint = std::function<video::SColor(video::SColor own, const Tiling::Vec &at)>;

	struct Opts
	{
		const Tiling &tiling;
		const Places &places;
		Budget &budget;
		TileStats &stats;
		video::IVideoDriver *driver; // none: tiles go to the GPU as they're drawn
		std::string owner;           // its name in the Memory tab (library/trace/owned.h)
		Paint paint;
		bool boxes = false; // each tile's land on the card as boxes too (tiles/boxes.h), with a driver
		const Grain *grain = nullptr; // the grain the boxes wear (none: their colours alone)
	};
	explicit Held(Opts o);
	~Held();

	struct Entry
	{
		std::vector<irr_ptr<TileBuffer>> parts;
		// the same land by the child it lies in, for standing in behind it
		// (behind()): made as it's taken, its own indices over `parts`'
		// vertices (one buffer, merged: quarter())
		std::array<std::vector<irr_ptr<TileBuffer>>, 4> quarters;
		struct Range
		{
			u32 v0 = 0, v1 = 0, i0 = 0, i1 = 0; // its vertices and indices in the merged buffer
		};
		std::array<Range, 4> ranges;
		bool merged = false; // parts is one buffer, the quarters' ranges in it (else they're its parts by quarter)
		std::vector<std::vector<video::SColor>> own; // each part's vertices' own colours (under a tint)
		u32 painted = 0; // the tint it's coloured by (m_tints)
		bool ready = false;
		bool sketch = false; // ready, but only a stand-in till it's built (Generator::sketch)
		u32 used = 0; // the frame it was last wanted or drawn
		u32 whole = 0; // the frame it was last drawn as itself, not split
		size_t bytes = 0; // its mesh's (what evict() keeps the tiles under)
		size_t ram = 0;   // of those, still in RAM (Paint::Never lets go of what's on the card: release())
		std::unique_ptr<Boxes> boxes; // with Opts::boxes
	};

	// Choosings so far (not frames: standing still, nothing's chosen, and nothing ages).
	u32 frame() const { return m_frame; }
	void tick() { m_frame++; }

	Entry &entry(const Key &key) { return m_tiles[key]; } // made if it isn't held
	Entry *find(const Key &key);
	const Entry *find(const Key &key) const;
	size_t size() const { return m_tiles.size(); }
	size_t bytes() const { return m_bytes; }

	// One built: its buffers, painted, on the GPU. Whether it wasn't ready before.
	bool take(Workers::Result &built);
	// A retaken tile's old buffers, a few a frame.
	void letGo();

	// Each verb below: whether it let any tile go (what's drawn is chosen again).
	bool tint(std::shared_ptr<const Tint> tint);
	bool trim();
	bool touch();
	bool evict();

	// Whether some held tile isn't in the tint's colours yet.
	bool stale() const { return m_swept != m_tints; }
	// Tiles still in another tint's colours, within the budget: `first` first.
	void repaint(const std::vector<Key> &first);
	size_t unpainted() const;
	void report() const; // what it holds, to the debugger (trace::owned)

private:
	void quarter(Entry &e, const std::array<aabb3f, 4> &boxes); // a merged tile's quarters, over its own vertices
	void paint(const Key &key, Entry &e) const; // its colours, tinted or its own
	void upload(TileBuffer &buffer) const;      // to the GPU, if there's a driver
	void release(Entry &e);                     // its buffers the driver holds let go of in RAM
	void drop(std::map<Key, Entry>::iterator &it); // let go of, its bytes with it

	const Tiling &m_tiling;
	const Places &m_places;
	Budget &m_budget;
	TileStats &m_stats;
	video::IVideoDriver *m_driver;
	const std::string m_owner;
	const Paint m_paint;
	const bool m_boxes;
	const Grain *m_grain;
	std::map<Key, Entry> m_tiles;
	// a retaken tile's old buffers, let go of a few a frame (sprint 139: each deleted on the card in its install)
	std::vector<irr_ptr<TileBuffer>> m_letting_go;
	u32 m_frame = 0;
	size_t m_bytes = 0; // every held tile's (Entry::bytes)
	size_t m_ram = 0;   // of those, in RAM (Entry::ram)
	std::shared_ptr<const Tint> m_tint;
	u32 m_tints = 0; // tints set so far: a tile painted by this one is up to date
	u32 m_swept = 0; // the tint every held tile's been painted by, once repaint() finds none left
	std::chrono::steady_clock::time_point m_touched{}; // when its buffers on the card were last touched (touch)
};

} // namespace far
