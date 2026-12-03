// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/order.h"
#include "src/client/views/game/far/tiles/preview.h"
#include <algorithm>
#include <map>
#include <tuple>

namespace far::order {

namespace {

std::vector<std::pair<float, TileKey>> withStandIns(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const std::function<bool(const TileKey &)> &ready);
void sorted(std::vector<std::pair<float, TileKey>> &want);

} // namespace

std::vector<std::pair<float, TileKey>> of(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const Eye &eye, const std::function<bool(const TileKey &)> &ready)
{
	std::vector<std::pair<float, TileKey>> out =
			eye.hurried ? preview::of(want, tiling, ready) : eye.stand_in > 0 ? withStandIns(want, tiling, ready) : want;
	sorted(out);
	return out;
}

namespace {

std::vector<std::pair<float, TileKey>> withStandIns(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const std::function<bool(const TileKey &)> &ready)
{
	// a hair before what it stands for: an ancestor's never farther than its tile, but may tie
	constexpr float BEFORE = 1e-3f;
	using Id = std::tuple<s32, s32, s32, s32>;
	const auto id = [](const TileKey &k) { return Id{ k.level, k.x, k.z, k.face }; };
	std::map<Id, size_t> at; // each tile's place in out, wanted or standing in
	std::vector<std::pair<float, TileKey>> out;
	const auto put = [&](float priority, const TileKey &key) {
		const auto it = at.find(id(key));
		if (it == at.end())
			at.emplace(id(key), out.size()), out.emplace_back(priority, key);
		else
			out[it->second].first = std::min(out[it->second].first, priority);
	};
	for (const auto &[priority, key] : want) {
		put(priority, key);
		if (priority < 0)
			continue; // a root: nothing over it
		TileKey up = key;
		for (int i = 1; i <= STANDS && up.level < tiling.top(key.face); i++) {
			up = { up.level + 1, up.x >> 1, up.z >> 1, up.face };
			if (!ready(up))
				put(priority - BEFORE * i, up);
		}
	}
	return out;
}

void sorted(std::vector<std::pair<float, TileKey>> &want)
{
	std::stable_sort(want.begin(), want.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
}

} // namespace

} // namespace far::order
