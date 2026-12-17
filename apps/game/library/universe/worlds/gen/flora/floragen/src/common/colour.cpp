// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/common/colour.h"

namespace flora::colour {

namespace {

struct Channels
{
	fix r, g, b;
};
Channels channels(uint32_t c);

} // namespace

uint32_t rgb(fix r, fix g, fix b)
{
	const auto byte = [](fix v) { return (uint32_t)clamp(roundInt(v * 255), 0, 255); };
	return (byte(r) << 16) | (byte(g) << 8) | byte(b);
}

uint32_t blend(uint32_t from, uint32_t to, fix t)
{
	const Channels a = channels(from), b = channels(to);
	return rgb(lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t));
}

namespace {

Channels channels(uint32_t c)
{
	return { ratio((c >> 16) & 255, 255), ratio((c >> 8) & 255, 255), ratio(c & 255, 255) };
}

} // namespace

} // namespace flora::colour
