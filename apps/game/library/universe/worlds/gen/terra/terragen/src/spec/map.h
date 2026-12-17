// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/terra/terragen/src/base/sphere.h"

/*
	The world's map coordinates: u round the equator from longitude −½ turn,
	v from the north pole to the south, each 0..1. What the create screen's
	map, the atlas and the tools lay the sphere out by.
*/
namespace terragen::map {

Place place(fix u, fix v);
fix u(const Dir &d);
fix v(const Dir &d);
inline fix u(const Place &p) { return u(p.dir()); }
inline fix v(const Place &p) { return v(p.dir()); }

} // namespace terragen::map
