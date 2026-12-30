#include "library/universe/entities/navigate/src/far.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <vector>

namespace navigate {

namespace {
// How far to the side of the straight way there it'll look for one round, tiles.
constexpr int ROUND = 32;
constexpr size_t MOST = 60000; // tiles looked at
}

Far::Tile Far::tileOf(const v3f &at)
{
	return { (int)std::floor(at.X / TILE), (int)std::floor(at.Z / TILE) };
}

std::optional<v3f> Far::toward(const v3f &from, const v3f &goal) const
{
	const v3f way(goal.X - from.X, 0, goal.Z - from.Z);
	const float far = way.getLength();
	if (far <= NEAR && m_shut.empty())
		return goal;
	const Tile start = tileOf(from), end = tileOf(goal);
	// the straight way, while nothing on it is shut
	const auto straight = [&](float reach) {
		Tile was = start;
		for (float t = 1; t <= reach; t += 1) {
			const Tile now = tileOf(from + way * (t / far));
			if (now != was && !open(was, now))
				return false;
			was = now;
		}
		return true;
	};
	if (far > 0 && straight(far))
		return far <= NEAR ? goal : from + way * (AHEAD / far);

	const int least_x = std::min(start.first, end.first) - ROUND, most_x = std::max(start.first, end.first) + ROUND;
	const int least_z = std::min(start.second, end.second) - ROUND, most_z = std::max(start.second, end.second) + ROUND;
	const auto left = [&](const Tile &t) { return std::hypot(float(t.first - end.first), float(t.second - end.second)); };
	struct Seen { float cost; Tile before; };
	std::map<Tile, Seen> seen{ { start, { 0, start } } };
	using Open = std::pair<float, Tile>;
	std::priority_queue<Open, std::vector<Open>, std::greater<>> next;
	next.push({ left(start), start });
	bool found = start == end;
	while (!next.empty() && !found && seen.size() < MOST) {
		const auto [worth, t] = next.top();
		next.pop();
		const float cost = seen.at(t).cost;
		if (worth > cost + left(t) + 1e-3f)
			continue;
		for (const auto &[dx, dz] : WAYS) {
			const Tile to{ t.first + dx, t.second + dz };
			if (to.first < least_x || to.first > most_x || to.second < least_z || to.second > most_z || !open(t, to))
				continue;
			const auto [it, made] = seen.try_emplace(to, Seen{ cost + 1, t });
			if (!made && it->second.cost <= cost + 1)
				continue;
			it->second = { cost + 1, t };
			next.push({ cost + 1 + left(to), to });
			found |= to == end;
		}
	}
	if (!found)
		return std::nullopt;
	std::vector<Tile> tiles;
	for (Tile t = end; t != start; t = seen.at(t).before)
		tiles.push_back(t);
	if (tiles.empty())
		return goal;
	std::reverse(tiles.begin(), tiles.end());
	// the next tile, or the one after if it's on the same line
	size_t i = 0;
	if (tiles.size() > 1 && tiles[1].first - tiles[0].first == tiles[0].first - start.first && tiles[1].second - tiles[0].second == tiles[0].second - start.second)
		i = 1;
	if (tiles[i] == end)
		return goal;
	return v3f((tiles[i].first + 0.5f) * TILE, from.Y, (tiles[i].second + 0.5f) * TILE);
}

void Far::shut(const v3f &from, const v3f &to)
{
	const Tile a = tileOf(from);
	// the first tile's edge on the way there
	const v3f way(to.X - from.X, 0, to.Z - from.Z);
	const float far = way.getLength();
	Tile was = a;
	for (float t = 0.5f; t <= far && was == a; t += 0.5f) {
		const Tile now = tileOf(from + way * (t / far));
		if (now != a) {
			// (over a corner, both the ways round it)
			const Tile beside = { now.first, a.second }, above = { a.first, now.second };
			for (const Tile &c : { now, beside, above })
				if (c != a) {
					m_shut.insert({ a, c });
					m_shut.insert({ c, a });
				}
			was = now;
		}
	}
}

} // namespace navigate
