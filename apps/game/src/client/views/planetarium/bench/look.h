// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

namespace planetarium {

/*
	How the lab looks at the land (planning/sprint-180-terragen-bench.md, step 1): a camera that leans to see a range
	across, a sun set by hand apart from the time of day, the land's heights drawn taller, shadows, and holes shown as
	holes. Plain data, the page's (planetarium.look); off, the planetarium is as the menu and the game have it.
*/
struct Look
{
	// What colours the land: its own, its height (a ramp and contours), its slope (bands), or its roughness (how
	// fast it turns a block at a time: steps, spikes and seams light up)
	enum class Colour : int { Natural, Height, Slope, Roughness };

	bool on = false;
	double tilt = 1.1;        // radians from straight down a camera that isn't leaning yet is asked to (its own from there: lean)
	double azimuth = 5.5;     // the sun's bearing, radians clockwise from north (5.5: the north-west, a map's)
	double elevation = 0.45;  // its height over the horizon, radians
	double lift = 1;          // the land drawn this many times as tall
	double relief = 1.5;      // slopes shaded this many times as steep
	bool shadows = true;      // the land casts them
	bool holes = true;        // where no land's drawn shows magenta, not space
	Colour colour = Colour::Natural;
	double ramp = 400;        // blocks over the sea the height colours span
};

} // namespace planetarium
