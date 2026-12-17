// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include <json/json.h>
#include <mutex>
#include <string>
#include <vector>

namespace lab {

/*
	The grid's making, stage by stage (sprint 180, step 5): the land as the plates left it, as the coasts and the
	ice cut it, after each round of the erosion, and the water over it (terragen::gridStages), each drawn as a map:
	equirectangular (row 0 north, column 0 longitude −π, as the planet's painted layers are), its heights coloured
	and shaded. Made once for the world shown (a grid built afresh: seconds), on the bridge's worker, behind a lock.
*/
class Stages
{
public:
	// The stages' names, in order (made the first time, for this world)
	Json::Value names(const terragen::WorldCode &code);
	// One stage drawn `width` pixels across (half as high): { width, height, rgba: base64 }
	Json::Value map(const terragen::WorldCode &code, int index, int width);

private:
	const std::vector<terragen::GridStage> &made(const terragen::WorldCode &code);
	std::mutex m_lock;
	std::string m_for; // the world's key the stages are of
	std::vector<terragen::GridStage> m_stages;
	double m_top = 1; // the highest land of any stage, blocks: every stage's colours on one scale
};

} // namespace lab
