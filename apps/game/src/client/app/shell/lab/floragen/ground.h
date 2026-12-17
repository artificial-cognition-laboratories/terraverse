// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/grow/ground.h"
#include "src/client/views/scenes/quads.h"
#include "src/client/app/shell/lab/floragen/specimen.h"
#include <string>
#include <vector>

namespace lab::floragen {

/*
	The ground a specimen stands on (sprint 173): one of a few shapes (flat, a slope, a bank, a cliff's edge, a
	ledge, beside a boulder, in a hollow, on a knoll, in a crevice), how steep, made into the column heights the
	plant grows to (flora::Ground), and drawn as the world's voxel ground round it: its site's grass on top, soil a
	block under it, rock below that and where the shape is rock.
*/
namespace ground {

struct Shape
{
	const char *id, *label;
};
const std::vector<Shape> &shapes();
// Throws std::runtime_error for no such shape.
int shapeOf(const std::string &id);

const int32_t REACH = 24; // columns each way the ground's made out to

// The column heights its shape makes, REACH each way
flora::Ground heights(const Lay &lay);

// The ground drawn out `radius` columns round the foot (a disc), coloured for its site; and its lowest and highest
// tops in it, blocks (what's framed)
struct Land
{
	shell::Quads::Mesh mesh;
	float low = 0, high = 0;
};
Land land(const Lay &lay, int32_t radius, const flora::Site &site);

} // namespace ground

} // namespace lab::floragen
