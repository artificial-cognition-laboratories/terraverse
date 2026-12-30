// Terraverse: which way to go for somewhere far, before the ground on the way's been seen.
#pragma once

#include "library/universe/entities/navigate/src/cell.h"
#include <optional>
#include <set>
#include <utility>

namespace navigate {

/*
	The land in tiles: a way over them to the goal, straight till something's found to be shut, and round what is. It
	only learns from trying: a tile it couldn't get into from the one it was in.
*/
class Far
{
public:
	static constexpr int TILE = 16;      // nodes a side
	static constexpr float NEAR = 40;    // nodes: nearer than this, the goal itself
	static constexpr float AHEAD = 30;   // nodes: how far on it's sent at a time

	// Where to head for now; the goal itself once it's near. None: every way there's been found shut.
	std::optional<v3f> toward(const v3f &from, const v3f &goal) const;
	// It couldn't get from here to there.
	void shut(const v3f &from, const v3f &to);
	size_t shuts() const { return m_shut.size(); }

private:
	using Tile = std::pair<int, int>;
	static Tile tileOf(const v3f &at);
	bool open(const Tile &a, const Tile &b) const { return !m_shut.count({ a, b }); }

	std::set<std::pair<Tile, Tile>> m_shut; // each way
};

} // namespace navigate
