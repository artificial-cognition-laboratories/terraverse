/*
Terraverse

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation; either version 2.1 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License along
with this program; if not, see <https://www.gnu.org/licenses/>.
*/

#include "tests/unit/unit.h"

#include <cstdio>
#include <unordered_set>
#include <unordered_map>
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/dummymap.h"


TEST_CASE("Map: the mapgen limit ends on a block boundary")
{
	// limit must end on a mapblock boundary
	CHECK(MAX_MAP_GENERATION_LIMIT % MAP_BLOCKSIZE == (int)MAP_BLOCKSIZE - 1);

	// objectpos_over_limit should do exactly this except the last node
	// actually spans from LIMIT-0.5 to LIMIT+0.5
	float limit_times_bs = MAX_MAP_GENERATION_LIMIT * BS;
	CHECK(objectpos_over_limit(v3f(limit_times_bs-BS/2)) == false);
	CHECK(objectpos_over_limit(v3f(limit_times_bs)) == false);
	CHECK(objectpos_over_limit(v3f(limit_times_bs+BS/2)) == false);
	CHECK(objectpos_over_limit(v3f(limit_times_bs+BS)) == true);

	CHECK(objectpos_over_limit(v3f(-limit_times_bs+BS/2)) == false);
	CHECK(objectpos_over_limit(v3f(-limit_times_bs)) == false);
	CHECK(objectpos_over_limit(v3f(-limit_times_bs-BS/2)) == false);
	CHECK(objectpos_over_limit(v3f(-limit_times_bs-BS)) == true);

	// blockpos_over_max_limit
	s16 limit_block = MAX_MAP_GENERATION_LIMIT / MAP_BLOCKSIZE;
	CHECK(blockpos_over_max_limit(v3s16(limit_block)) == false);
	CHECK(blockpos_over_max_limit(v3s16(limit_block+1)) == true);
	CHECK(blockpos_over_max_limit(v3s16(-limit_block)) == false);
	CHECK(blockpos_over_max_limit(v3s16(-limit_block-1)) == true);
}

TEST_CASE("Map: forEachNodeInArea visits the whole area")
{
	unit::Defs defs;
	v3s16 minp_visit(-10, -10, -10);
	v3s16 maxp_visit(20, 20, 10);
	v3s16 dims_visit = maxp_visit - minp_visit + v3s16(1, 1, 1);
	s32 volume_visit = (s32)dims_visit.X * (s32)dims_visit.Y * (s32)dims_visit.Z;

	v3s16 minp = minp_visit - v3s16(1, 1, 1);
	v3s16 maxp = maxp_visit + v3s16(1, 1, 1);
	DummyMap map(&defs, getNodeBlockPos(minp), getNodeBlockPos(maxp));

	v3s16 p1(0, 10, 5);
	MapNode n1(defs.content.stone);
	map.setNode(p1, n1);

	v3s16 p2(-1, 15, 5);
	MapNode n2(defs.content.torch);
	map.setNode(p2, n2);

	v3s16 p3 = minp_visit;
	MapNode n3(CONTENT_AIR);
	map.setNode(p3, n3);

	v3s16 p4 = maxp_visit;
	MapNode n4(defs.content.lava);
	map.setNode(p4, n4);

	// These positions should not be visited.
	map.setNode(minp, MapNode(defs.content.water));
	map.setNode(maxp, MapNode(defs.content.water));

	s32 n_visited = 0;
	std::unordered_set<v3s16> visited;
	v3s16 minp_visited(0, 0, 0);
	v3s16 maxp_visited(0, 0, 0);
	std::unordered_map<v3s16, MapNode> found;
	map.forEachNodeInArea(minp_visit, maxp_visit, [&](v3s16 p, MapNode n) -> bool {
		n_visited++;
		visited.insert(p);
		minp_visited.X = std::min(minp_visited.X, p.X);
		minp_visited.Y = std::min(minp_visited.Y, p.Y);
		minp_visited.Z = std::min(minp_visited.Z, p.Z);
		maxp_visited.X = std::max(maxp_visited.X, p.X);
		maxp_visited.Y = std::max(maxp_visited.Y, p.Y);
		maxp_visited.Z = std::max(maxp_visited.Z, p.Z);

		if (n.getContent() != CONTENT_IGNORE)
			found[p] = n;

		return true;
	});

	CHECK(n_visited == (s32)volume_visit);
	CHECK((s32)visited.size() == (s32)volume_visit);
	CHECK(minp_visited == minp_visit);
	CHECK(maxp_visited == maxp_visit);

	CHECK(found.size() == (size_t)4);
	CHECK(found.find(p1) != found.end());
	CHECK(found[p1].getContent() == (content_t)n1.getContent());
	CHECK(found.find(p2) != found.end());
	CHECK(found[p2].getContent() == (content_t)n2.getContent());
	CHECK(found.find(p3) != found.end());
	CHECK(found[p3].getContent() == (content_t)n3.getContent());
	CHECK(found.find(p4) != found.end());
	CHECK(found[p4].getContent() == (content_t)n4.getContent());
}

TEST_CASE("Map: forEachNodeInArea on a blank map visits once, invalid")
{
	unit::Defs defs;
	DummyMap map(&defs, v3s16(0, 0, 0), v3s16(-1, -1, -1));

	v3s16 invalid_p(0, 0, 0);
	bool visited = false;
	map.forEachNodeInArea(invalid_p, invalid_p, [&](v3s16 p, MapNode n) -> bool {
		bool is_valid_position = true;
		CHECK(n == map.getNode(p, &is_valid_position));
		CHECK(!is_valid_position);
		CHECK(!visited);
		visited = true;
		return true;
	});
	CHECK(visited);
}

TEST_CASE("Map: forEachNodeInArea on an empty area visits nothing")
{
	unit::Defs defs;
	DummyMap map(&defs, v3s16(), v3s16());
	map.forEachNodeInArea(v3s16(0, 0, 0), v3s16(-1, -1, -1), [&](v3s16 p, MapNode n) -> bool {
		CHECK(false); // Should be unreachable
		return true;
	});
}
