// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	A blast (sprint 154): energy released at a point, felt as a pressure front that falls with distance.
	Real blasts scale by the charge's cube root (Hopkinson–Cranz): at a scaled distance Z = R / W^⅓, W its
	TNT equivalent in kg, every charge does the same. The peak overpressure is Kinney and Graham's fit; the
	impulse (what pushes and cuts) a power law fitted to Kingery–Bulmash over the reach that matters.
*/
namespace blast {

constexpr double TNT = 4.184e6;          // J a kilogram of TNT releases
constexpr double AIR = 101325;           // Pa: the air's own pressure, at sea level
constexpr double HURTS = 15e3, KILLS = 200e3; // Pa of overpressure: where it starts to harm, and where it's a life
constexpr double CLOSEST = 0.3;          // m/kg^⅓: nearer than this, the fits don't hold; taken as this

// A charge of `joules` as kilograms of TNT.
double tnt(double joules);

// Its peak overpressure `metres` off (Pa).
double overpressure(double metres, double kg);

// Its impulse `metres` off: the pressure over the time it lasts (Pa·s).
double impulse(double metres, double kg);

// The harm its overpressure does, as a share of a life: 0 below HURTS, 1 at KILLS.
double harm(double pascals);

} // namespace blast
