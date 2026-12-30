// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The contract's `world` place (x east, y north, z up, metres) and the engine's axes (x east, y up, z north, nodes),
// each to the other: every place a body says or is told goes through here.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <json/json.h>
#include <cmath>
#include <initializer_list>

namespace headless::place {

inline v3f said(v3f engine) { return v3f(engine.X, engine.Z, engine.Y); }
inline v3f heard(v3f world) { return v3f(world.X, world.Z, world.Y); }

inline Json::Value list(std::initializer_list<float> v)
{
	Json::Value out(Json::arrayValue);
	for (const float x : v)
		out.append(x);
	return out;
}

// To a centimetre, for a reader who isn't a control loop.
inline double round(double v) { return std::round(v * 100) / 100; }
inline Json::Value rounded(v3f engine)
{
	const v3f p = said(engine);
	Json::Value out(Json::arrayValue);
	for (const float x : { p.X, p.Y, p.Z })
		out.append(round(x));
	return out;
}

} // namespace headless::place
