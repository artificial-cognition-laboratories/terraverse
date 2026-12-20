// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <deque>
#include <memory>

class MapBlockMesh;
namespace frame { class Budget; }

/*
	Blocks' meshes replaced, freed a few a frame within the frame's budget
	(sprint 133): freeing one (its buffers on the card, its arrays) was much of
	adopting its successor, and a burst of them an 18 ms frame. Already taken
	out of the draw list (ClientMap::invalidateMapBlockMesh) when handed over.
*/
class RetiredMeshes
{
public:
	RetiredMeshes();
	~RetiredMeshes();
	void add(MapBlockMesh *mesh);
	void step(frame::Budget &budget);

private:
	std::deque<std::unique_ptr<MapBlockMesh>> m_meshes;
};
