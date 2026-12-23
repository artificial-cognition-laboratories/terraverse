// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/build/make/surface/terrain.h"
#include <cstdint>
#include <climits>
#include <optional>
#include <string>
#include <vector>

/*
	Far tiles kept on disk between runs (sprint 110): a planet opened before
	shows at once, its tiles read rather than built, and the world model
	isn't needed till a tile is missing. Kept by what decides a tile: the
	sources it's built from (FAR_SOURCES: any change to generation builds
	them afresh), the horizon (the code, the sea, the game's block ids) and
	the body's place on the atlas. Thread-safe: the far view's workers share one.

	Bounded (CAP_BYTES, every world's together): as tiles are written, now and
	then the least recently used go, read counting as used, so a world opened
	often keeps its planet and a long journey's fine tiles make way. Its own
	world's coarse tiles (Opts::hold up: what's made in the background, once,
	order::forehand) are never swept, nor counted against the cap.
*/
namespace far {

// The hash of the sources a far tile is built from (generated: src/CMakeLists.txt); in a release, "stable": a
// release keeps its tiles by FAR_FORMAT and the world alone, so the next release reads them (sprint 151)
extern const char FAR_SOURCES[];
// What a built tile holds, and how it looks: bumped whenever a change shows in a tile, never otherwise, so kept
// tiles (and their plants' shapes) outlive releases. TestFarFormat pins it to the tiles a small planet builds.
constexpr int FAR_FORMAT = 13; // 13: soils by their rock, painted from their matter, under covers (sprint 194, TF31); 12: rocks are the matter's blends, fourteen more, ores in their rock (sprint 192, TF30); 11: a cone's branches shorten all the way up its stem (sprint 178); 10: a world's plants its mods' species, rooted, flared and fruiting (sprint 176, TF28); 9: a coarse plant voxel shows what fills most of it, not its highest ranked part (sprint 174); 8: grass, its swards in the tiles' plants (sprint 170)

class TileCache
{
public:
	static constexpr uintmax_t CAP_BYTES = (uintmax_t)512 << 20;
	static constexpr uintmax_t SWEEP_EVERY = (uintmax_t)32 << 20; // bytes written between sweeps

	struct Opts
	{
		const std::string &root; // the engine's cache folder: other sources' tiles there are removed
		const Horizon &horizon;
		const planet::Atlas &atlas;
		int body;
		uintmax_t cap = CAP_BYTES; // what every world's together are swept down under
		s32 hold = INT32_MAX;     // this world's tiles from this level up are kept whatever the cap
	};
	explicit TileCache(const Opts &o);

	std::optional<Tile> load(const TileKey &key) const;
	// The tiles kept for this world, by their files (some may be swept before they're read)
	std::vector<TileKey> kept() const;
	void save(const Tile &tile) const;

	// Down to under the cap if it's over, least recently used first (save()
	// calls it; public for the tests)
	void sweep() const;

private:
	std::string path(const TileKey &key) const;

	std::string m_base; // every world's
	std::string m_dir;  // this one's
	std::string m_plants;
public:
	// Where its world's tiles are kept (named by what they're built from, and the world).
	const std::string &dir() const { return m_dir; }
	// Where its world's plants' shapes are kept: by what they're built from and the world's code alone (not the
	// horizon's block ids), never swept (Stands::bake makes them all once, sprint 151)
	const std::string &plants() const { return m_plants; }
private:
	uintmax_t m_cap;
	s32 m_hold;
};

} // namespace far
