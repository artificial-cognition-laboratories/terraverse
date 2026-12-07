// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/order.h"
#include "src/client/views/game/far/tiles/key.h"
#include "src/client/views/game/far/tiles/preview.h"
#include <algorithm>
#include <map>
#include <tuple>

namespace far::order {

namespace {

std::vector<std::pair<float, TileKey>> withStandIns(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const std::function<bool(const TileKey &)> &ready, s32 kept_from);
void sorted(std::vector<std::pair<float, TileKey>> &want);

} // namespace

std::vector<std::pair<float, TileKey>> of(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const Eye &eye, const std::function<bool(const TileKey &)> &ready, s32 kept_from)
{
	std::vector<std::pair<float, TileKey>> out =
			eye.hurried ? preview::of(want, tiling, ready) : eye.stand_in > 0 ? withStandIns(want, tiling, ready, kept_from) : want;
	sorted(out);
	return out;
}

namespace {

std::vector<std::pair<float, TileKey>> withStandIns(const std::vector<std::pair<float, TileKey>> &want,
		const Tiling &tiling, const std::function<bool(const TileKey &)> &ready, s32 kept_from)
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
		// its kept ancestor (made ahead: read, not built)
		if (key.level < kept_from && kept_from <= tiling.top(key.face)) {
			const s32 down = kept_from - key.level;
			const TileKey kept{ kept_from, key.x >> down, key.z >> down, key.face };
			if (!ready(kept))
				put(priority - BEFORE * (STANDS + 1), kept);
		}
	}
	return out;
}

} // namespace

std::vector<TileKey> forehand(const Tiling &tiling)
{
	// each level's tiles within the tiling, the roots' down, coarsest first; stopped once a level's past the most
	std::vector<std::vector<TileKey>> levels;
	std::vector<TileKey> at;
	for (const TileKey &root : tiling.roots())
		if (tiling.within(root))
			at.push_back(root);
	size_t total = 0;
	while (!at.empty()) {
		total += at.size();
		if (total > FOREHAND_MOST)
			break; // (this level and finer: too many)
		levels.push_back(at);
		std::vector<TileKey> finer;
		for (const TileKey &k : at) {
			if (k.level <= FOREHAND)
				continue;
			for (s32 c = 0; c < 4; c++) {
				const TileKey child = Key(k).child(c).tile();
				if (tiling.within(child))
					finer.push_back(child);
			}
		}
		at = std::move(finer);
	}
	std::vector<TileKey> out;
	for (const std::vector<TileKey> &l : levels)
		out.insert(out.end(), l.begin(), l.end());
	return out;
}

namespace {

void sorted(std::vector<std::pair<float, TileKey>> &want)
{
	std::stable_sort(want.begin(), want.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
}

} // namespace

} // namespace far::order
