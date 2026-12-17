// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/sound/src/voice.h"
#include <algorithm>
#include <cmath>

namespace sound {

namespace {
constexpr float SEA_AIR = 1.225f;   // kg/m³
constexpr float ABSORB_DB = 0.05f;  // dB/m lost above ~5 kHz in sea-level air (ISO 9613-1, ~20 °C, half humid)
constexpr float VACUUM = 1e-4f;     // kg/m³: thinner than this carries nothing a person hears
constexpr float SPEED = 343.0f;     // m/s: sound in sea-level air
constexpr float FUSED = 3.0f;      // m: a reflection from nearer comes back within ~17 ms and is heard as part of
                                   // the sound itself (the precedence effect); the ground under a step is in its grain
const Matter STONE{Hold::SOLID, {}, {}, {}};

float ratio(const std::optional<float> &a, const std::optional<float> &b)
{
	return a && b ? *a / *b : 1.0f;
}

float decibels(float db)
{
	return std::pow(10.0f, db / 20.0f);
}
} // namespace

Voice shape::grain(const Matter &recorded, const Matter &place, float force)
{
	// Amplitude goes as the root of energy; a harder blow also sounds a touch lower (more mass moved), and a softer
	// one duller (too gentle to crack). Brighter than recorded can't be made: a hard take is its own set.
	const float f = std::clamp(force, 0.05f, 16.0f);
	// A lighter substance than the one recorded rings a little higher; a harder one a little brighter. Small
	// nudges, a grain recorded on gravel standing in for a near cousin, never a stretch to another surface.
	const float pitch = std::pow(ratio(recorded.density, place.density), 0.15f) * std::pow(f, -0.04f);
	const float highs = std::pow(ratio(place.hardness, recorded.hardness), 0.3f) * std::pow(f, 0.15f);
	return {std::clamp(std::sqrt(f), 0.1f, 3.0f), std::clamp(pitch, 0.8f, 1.25f), std::clamp(highs, 0.3f, 1.0f)};
}

Voice medium::through(const Medium &m, float metres, Path path)
{
	Voice air;
	if (m.liquid) {
		// water to an ear under it: the sound arrives, but the ear can't take it in; dull and quieter
		air = {0.5f, 1.0f, 0.12f};
	} else if (m.density < VACUUM) {
		air = {0.0f, 1.0f, 0.0f};
	} else {
		// what reaches the ear goes as the root of the air's density (its impedance, the speed of sound
		// barely changing); thinner air also loses its highs faster with distance
		const float thin = m.density / SEA_AIR;
		const float loss = ABSORB_DB * metres / std::sqrt(std::min(thin, 1.0f));
		air = {std::min(std::sqrt(thin), 1.5f), 1.0f, std::clamp(decibels(-loss), 0.05f, 1.0f)};
	}
	if (path == Path::AIR)
		return air;
	// the body carries its own sounds whatever the air: muffled, but always there (the Moon: only these)
	const Voice bone{0.5f, 1.0f, 0.25f};
	return air.gain >= bone.gain ? air : bone;
}

Voice space::blocked(float solids)
{
	// each solid cell between: a little quieter, a lot duller (the highs don't bend round or pass through)
	const float n = std::max(solids, 0.0f);
	return {std::max(std::pow(0.6f, n), 0.05f), 1.0f, std::max(std::pow(0.35f, n), 0.02f)};
}

space::Echo space::echo(const std::vector<Path> &paths)
{
	// Each path's share of the sound is 1/N. Its first bounce throws back toward the ear as squarely as it met
	// (Lambert); what's still bouncing after two is the tail; every bounce after the first is a step in its decay.
	float early = 0, delayed = 0, late = 0, kept = 0, steps = 0, metres = 0, hits = 0, bright = 0, thrown = 0;
	for (const Path &p : paths) {
		float energy = 1;
		for (size_t i = 0; i < p.bounces.size(); i++) {
			const Bounce &b = p.bounces[i];
			const float a = absorption(b.met.value_or(STONE));
			energy *= 1 - a;
			bright += energy * std::clamp(1.0f - 1.2f * a, 0.1f, 1.0f);
			thrown += energy;
			metres += b.metres;
			hits++;
			if (i == 0 && b.metres > FUSED) {
				early += (1 - a) * b.facing;
				delayed += (1 - a) * b.facing * 2 * b.metres / SPEED;
			}
			if (i > 0) {
				kept += 1 - a;
				steps++;
			}
			if (i == 1)
				late += energy;
		}
		// the step that went to the sky: a bounce's worth of decay that kept nothing
		if (p.escaped && !p.bounces.empty())
			steps++;
	}
	const float n = std::max<float>(paths.size(), 1);
	const float path = hits > 0 ? metres / hits : 0;
	const float keep = steps > 0 ? std::clamp(kept / steps, 1e-3f, 0.999f) : 1e-3f;
	return {
		std::clamp(-std::log(1e-6f) * path / (SPEED * -std::log(keep)), 0.1f, 8.0f),
		std::clamp(early / n, 0.0f, 1.0f),
		early > 0 ? std::clamp(delayed / early, 0.0f, 0.3f) : 0.0f,
		std::clamp(late / n, 0.0f, 1.0f),
		std::clamp(path / SPEED, 0.0f, 0.1f),
		thrown > 0 ? bright / thrown : 1.0f,
	};
}

float space::absorption(const Matter &m)
{
	switch (m.hold) {
	case Hold::SOLID: // stone and ice throw back nearly everything; softer, wood, a little less
		return std::clamp(0.1f / (1.0f + m.hardness.value_or(3.0f)), 0.01f, 0.1f);
	case Hold::LOOSE: // the finer and lighter (snow, dust), the more it soaks up
		return std::clamp(0.3f * std::pow(2650.0f / m.density.value_or(2650.0f), 0.5f)
				* std::pow(1.0f / m.grain.value_or(1.0f), 0.1f), 0.1f, 0.8f);
	case Hold::TURF:
		return 0.45f;
	case Hold::FOLIAGE:
		return 0.6f;
	case Hold::PLANT:
		return 0.5f;
	case Hold::LIQUID: // a still surface throws sound back as well as stone
		return 0.02f;
	}
	return 0.3f;
}

} // namespace sound
