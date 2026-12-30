// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <optional>

class ServerActiveObject;

/*
	Where on a body a blow lands (sprint 185, for hands too since 208), by how high up its box: the head is the top of
	it, the legs the lower part. (Bone by bone is to come, with limbs lost.)
*/
namespace damage {

struct Part
{
	const char *name;
	float from; // of its height, the part's bottom
	float shot; // × a shot's harm there
	float blow; // × a blow's by hand
};

// `at` in nodes.
const Part &partAt(const ServerActiveObject &obj, v3f at);
// Where a line from `from` along `dir` (nodes) meets its box within `reach`, if it does.
std::optional<v3f> met(const ServerActiveObject &obj, v3f from, v3f dir, float reach);

} // namespace damage
