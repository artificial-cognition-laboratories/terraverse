// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/reverb.h"
#include <algorithm>
#include <cmath>

namespace audio {

#if TERRA_EFX
namespace {
constexpr float EASE = 0.6f;     // s: about how long a change in the surroundings takes to be heard whole
constexpr float NOTICED = 0.01f; // a change smaller than this (as a share) isn't worth re-making the effect for
// EFX's reverb as its presets play a room: its overall level, and its reflections' and tail's in a stone cave
// (EFX_REVERB_PRESET_CAVE), which an echo of 1 is
constexpr float LEVEL = 0.316f, CAVE_EARLY = 0.5f, CAVE_LATE = 0.706f;
} // namespace

Reverb::Reverb(Opts o) :
	m_efx(o.efx)
{
	m_efx.genEffects(1, &m_effect);
	m_efx.effecti(m_effect, AL_EFFECT_TYPE, AL_EFFECT_REVERB);
	m_efx.genSlots(1, &m_slot);
	check("making the reverb");
	apply();
}

Reverb::~Reverb()
{
	m_efx.sloti(m_slot, AL_EFFECTSLOT_EFFECT, AL_EFFECT_NULL);
	m_efx.deleteSlots(1, &m_slot);
	m_efx.deleteEffects(1, &m_effect);
}

void Reverb::step(float dtime)
{
	const float t = 1.0f - std::exp(-dtime / EASE);
	const auto ease = [t](float &now, float target) { now += (target - now) * t; };
	ease(m_now.decay, m_target.decay);
	ease(m_now.early, m_target.early);
	ease(m_now.delay, m_target.delay);
	ease(m_now.late, m_target.late);
	ease(m_now.after, m_target.after);
	ease(m_now.bright, m_target.bright);
	const auto moved = [](float a, float b) { return std::abs(a - b) > NOTICED * std::max(std::abs(b), 0.05f); };
	if (moved(m_now.decay, m_applied.decay) || moved(m_now.early, m_applied.early) || moved(m_now.delay, m_applied.delay) ||
			moved(m_now.late, m_applied.late) || moved(m_now.after, m_applied.after) || moved(m_now.bright, m_applied.bright))
		apply();
}

void Reverb::apply()
{
	// EFX's reverb (its I3DL2 model): the first reflections and the tail each as loud as the surroundings throw
	// them back (nothing: none, a plain is dry), the decay and delays as the paths found them, the highs as bright
	// as what was met keeps them
	const sound::space::Echo &e = m_now;
	m_efx.effectf(m_effect, AL_REVERB_GAIN, LEVEL);
	m_efx.effectf(m_effect, AL_REVERB_DECAY_TIME, std::clamp(e.decay, AL_REVERB_MIN_DECAY_TIME, AL_REVERB_MAX_DECAY_TIME));
	m_efx.effectf(m_effect, AL_REVERB_DECAY_HFRATIO, std::clamp(0.3f + 0.9f * e.bright, 0.1f, 2.0f));
	m_efx.effectf(m_effect, AL_REVERB_GAINHF, std::clamp(0.3f + 0.69f * e.bright, 0.0f, 1.0f));
	m_efx.effectf(m_effect, AL_REVERB_REFLECTIONS_GAIN, std::clamp(CAVE_EARLY * e.early, 0.0f, AL_REVERB_MAX_REFLECTIONS_GAIN));
	m_efx.effectf(m_effect, AL_REVERB_REFLECTIONS_DELAY, std::clamp(e.delay, 0.0f, AL_REVERB_MAX_REFLECTIONS_DELAY));
	m_efx.effectf(m_effect, AL_REVERB_LATE_REVERB_GAIN, std::clamp(CAVE_LATE * e.late, 0.0f, AL_REVERB_MAX_LATE_REVERB_GAIN));
	m_efx.effectf(m_effect, AL_REVERB_LATE_REVERB_DELAY, std::clamp(e.after, 0.0f, AL_REVERB_MAX_LATE_REVERB_DELAY));
	m_efx.effectf(m_effect, AL_REVERB_DENSITY, 1.0f);
	m_efx.effectf(m_effect, AL_REVERB_DIFFUSION, 1.0f);
	// a slot takes an effect's parameters when it's given it: given again, it hears the change
	m_efx.sloti(m_slot, AL_EFFECTSLOT_EFFECT, static_cast<ALint>(m_effect));
	m_applied = m_now;
	check("shaping the reverb");
}
#else
// No EFX (Apple's OpenAL): audio.cpp's reverbOn makes no reverb, but what holds one still names these to link
Reverb::Reverb(Opts o) :
	m_efx(o.efx)
{
	throw AudioError("making the reverb: this OpenAL has no effects extension (EFX)");
}

Reverb::~Reverb() = default;

void Reverb::step(float) {}
#endif

} // namespace audio
