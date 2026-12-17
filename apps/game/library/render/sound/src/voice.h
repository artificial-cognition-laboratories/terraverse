// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/src/catalogue.h"
#include <vector>

/*
	How a grain is heard: what it was recorded on against what it's played on, how hard, through what air and
	what's between. Each is a Voice, and they multiply: the engine plays the grain with their product (its
	gain, its rate, and an EFX low-pass's high-frequency gain). Fall-off by distance is OpenAL's, not here.
*/
namespace sound {

struct Voice
{
	float gain = 1;  // amplitude, 1 as recorded
	float pitch = 1; // playback rate
	float highs = 1; // gain above ~5 kHz (an EFX low-pass's GAINHF), 1 untouched

	Voice operator*(const Voice &o) const { return {gain * o.gain, pitch * o.pitch, highs * o.highs}; }
};

// The grain itself: its set's matter against the place's, and the event's force (1: as recorded, an ordinary
// step; 4: four times the energy).
namespace shape {
Voice grain(const Matter &recorded, const Matter &place, float force);
} // namespace shape

// The medium the sound crosses to reach the listener.
namespace medium {
struct Medium
{
	float density; // kg/m³ where the listener is: 1.225 Earth's air at sea level, 0.02 Mars, 0 a vacuum
	bool liquid;   // the listener's head under water
};
enum class Path {
	AIR,  // through the medium
	BODY, // the listener's own body: their feet and hands, heard through bone and suit in any air
};
Voice through(const Medium &m, float metres, Path path);
} // namespace medium

// What's between, and what's around.
namespace space {
// Solid cells a straight line from listener to source crosses (an average over a few lines, so it can be partial).
Voice blocked(float solids);

// One ray out from the listener, traced as sound goes: at what it meets it bounces on (mirrored off a face,
// scattered off leaves), until it escapes (goes its reach meeting nothing: to the sky, which keeps nothing) or
// it's been traced as far as is told.
struct Bounce
{
	float metres;              // from where the ray was (the ear, or the last bounce) to here
	float facing;              // 0..1: how squarely it met the surface (the cosine to its normal; 1 head on)
	std::optional<Matter> met; // none: something with no sound of its own, taken as stone
};
struct Path
{
	std::vector<Bounce> bounces;
	bool escaped; // it ended going its reach meeting nothing (else: traced as far as it's told, still bouncing)
};

// What the surroundings throw back, as the reverb plays it.
struct Echo
{
	float decay;  // s for the tail to fall 60 dB
	float early;  // 0..1: the first reflections' level, as a stone room's (EFX's early reflections)
	float delay;  // s before they come back: there and back, on average
	float late;   // 0..1: the tail's level, as a stone room's: what's still bouncing after two bounces
	float after;  // s from the first reflections to the tail: the way between bounces
	float bright; // 0..1: how much of its highs the echo keeps (soft surroundings swallow them first)
};
// The paths, gathered. A plain is nearly dry (the ground, then the sky), a stone hall rings long, a lone cliff
// throws back a slap with no tail.
Echo echo(const std::vector<Path> &paths);

// How much of a sound striking this matter it soaks up rather than throws back (a Sabine coefficient).
float absorption(const Matter &m);
} // namespace space

} // namespace sound
