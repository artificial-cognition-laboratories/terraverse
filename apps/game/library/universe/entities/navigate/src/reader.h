// Terraverse: a map block's ground into cells, from the very boxes and solids the body's physics is given for it.
#pragma once

#include "library/universe/entities/navigate/src/cell.h"
#include <vector>

namespace navigate {

/*
	Fed a block's nodes (what each is, and whether it stops a body), then its boxes and solids, in nodes from the block's
	least node's middle; done() is its cells. A node that stops a body and has neither was left out as buried: it's whole.
*/
class Reader
{
public:
	Reader();
	void node(int x, int y, int z, u16 what, u16 is, bool stops);
	void box(const aabb3f &box);
	// The convex hull of `points`, each from the node at `at`.
	void hull(const v3f &at, const std::vector<v3f> &points);
	Chunk done() const;

private:
	// Heights in a node, sixteenths: its middle in quarters (−x−z, +x−z, −x+z, +x+z), and by each side.
	struct Stands
	{
		bool any = false;
		bool sloped = false;    // of solids that slope, not boxes
		u8 centre = 0;          // a slope's height at its very middle
		u8 steep = 0;           // by each side, Cell's
		u8 from = 255;
		std::array<u8, 4> middle{}, sides{};
	};
	struct Node
	{
		u16 what = 0;
		u16 is = 0;
		bool stops = false;
		Stands stands;
	};
	std::vector<Node> m_nodes;
};

} // namespace navigate
