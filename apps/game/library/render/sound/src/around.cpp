// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/sound/src/around.h"
#include <algorithm>
#include <stdexcept>

namespace sound::space {

namespace {
constexpr float NEAR = 4;  // m at which a canopy's leaves count half
constexpr int RAYS = 48;   // as the game casts
const Matter GRANITE{Hold::SOLID, {}, 2700.0f, 6.0f}, TURF{Hold::TURF, {}, {}, {}},
		LEAVES{Hold::FOLIAGE, {}, 1500.0f, 2.0f}, WOOD{Hold::SOLID, {}, 700.0f, 2.0f};
// An ear 1.6 m over flat ground: rays down meet it once and go up to the sky, the rest escape at once
std::vector<Path> plain(const Matter &ground);
} // namespace

Around around(const std::vector<Path> &paths)
{
	if (paths.empty())
		return {0, 1};
	float leaves = 0, open = 0;
	for (const Path &p : paths) {
		open += p.escaped ? 1.0f : 0.0f;
		if (!p.bounces.empty() && p.bounces.front().met && p.bounces.front().met->hold == Hold::FOLIAGE)
			leaves += 1.0f / (1.0f + p.bounces.front().metres / NEAR);
	}
	const float n = float(paths.size());
	// (about half the sphere is overhead: a full canopy over it is all the leaves there are)
	return {std::min(1.0f, 2.0f * leaves / n), open / n};
}

namespace places {

std::optional<Place> named(std::string_view name)
{
	for (const Named &n : ALL)
		if (name == n.name)
			return n.place;
	return std::nullopt;
}

std::vector<Path> paths(Place place)
{
	switch (place) {
	case Place::PLAIN:
		return plain(TURF);
	case Place::WOOD: {
		std::vector<Path> wood;
		for (int i = 0; i < RAYS; i++) {
			const bool up = i < RAYS / 2; // overhead: the canopy; about: trunks and leaves
			const Matter &first = up || i % 2 ? LEAVES : WOOD;
			wood.push_back({{{up ? 5.0f : 4.0f, 0.6f, first}, {4, 0.6f, LEAVES}}, true});
		}
		return wood;
	}
	case Place::CLIFF: {
		std::vector<Path> cliff = plain(TURF);
		for (int i = 0; i < RAYS / 4; i++) // a quarter of the sky a stone face, met nearly square
			if (cliff[std::size_t(i)].bounces.empty())
				cliff[std::size_t(i)] = {{{20, 0.9f, GRANITE}}, true};
		return cliff;
	}
	case Place::HALL:
		return std::vector<Path>(RAYS, {{{6, 0.7f, GRANITE}, {6, 0.7f, GRANITE}, {6, 0.7f, GRANITE}}, false});
	case Place::CAVE: {
		std::vector<Path> cave;
		for (int i = 0; i < RAYS; i++) // walls near, the passage's length far; one way in twelve finds the mouth
			cave.push_back(i % 12 == 0 ? Path{{{18, 0.3f, GRANITE}}, true}
					: Path{{{3, 0.6f, GRANITE}, {9, 0.5f, GRANITE}, {3, 0.6f, GRANITE}}, false});
		return cave;
	}
	}
	throw std::logic_error("sound::space::places: a place with no paths");
}

} // namespace places

namespace {

std::vector<Path> plain(const Matter &ground)
{
	std::vector<Path> paths;
	for (int i = 0; i < RAYS; i++) {
		const float y = 1.0f - 2.0f * (float(i) + 0.5f) / RAYS;
		const float metres = 1.6f / -y;
		if (y < 0 && metres <= 24)
			paths.push_back({{{metres, -y, ground}}, true});
		else
			paths.push_back({{}, true});
	}
	return paths;
}

} // namespace

} // namespace sound::space
