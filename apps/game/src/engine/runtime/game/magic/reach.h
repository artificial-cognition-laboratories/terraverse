// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <optional>
#include <string_view>
#include <vector>

class NodeDefManager;
namespace engine { struct World; }
class ServerEnvironment;

/*
	What a spell reaches (sprint 184): where a bolt strikes, and where one lands, the blocks it heats or chills and
	the bodies it harms and throws. Positions in nodes.
*/
namespace magic::reach {

// A sphere, or (`half`) the half of it ahead along `dir`
struct Area
{
	v3f at, dir;
	float radius = 1;
	bool half = false;
};

// Where the line from `a` to `b` first meets a walkable block, or a body that isn't `caster` nor one of `past`: where,
// and the body's id (0: a block).
struct Struck
{
	v3f at;
	u16 body = 0;
};
std::optional<Struck> struck(ServerEnvironment &env, const NodeDefManager *ndef, v3f a, v3f b, u16 caster,
		const std::vector<u16> &past = {});
// Where an aim from `from` along `dir` meets a block or a body within `range` (nodes), or its end.
v3f aimed(engine::World &world, v3f from, v3f dir, float range, u16 caster);
// The ground under `at`: the first walkable block's top within `depth` below (from a little over it); none if none.
std::optional<v3f> ground(engine::World &world, v3f at, float depth);
// The living body (player or creature, not `caster` nor any of `hit`) nearest `at` within `within` m; with `along`, only
// one within ~20° of that way from `at`. Its id and middle.
struct Body
{
	u16 id;
	v3f at;
};
std::optional<Body> nearest(engine::World &world, v3f at, float within, u16 caster, const std::vector<u16> &hit,
		std::optional<v3f> along = std::nullopt);
// Every block in it brought to `kelvin`: heated to at least, or chilled to at most.
void temper(engine::World &world, const Area &area, float kelvin);
// Every player and creature in it but the caster: `harm` taken, thrown away at `push` m/s.
// What a spell does to each body it reaches.
struct Blow
{
	float harm = 0;
	float push = 0;              // m/s
	std::string_view element = ""; // stats::ELEMENTS
};
void bodies(engine::World &world, const Area &area, u16 caster, const Blow &blow);

} // namespace magic::reach
