// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/sound.h"
#include "src/client/app/output/sound/device.h"

namespace audio {

/*
	The surroundings, heard: one reverb every voice sends into, shaped as what's around the listener throws sound
	back (a cave rings long and bright, a wood a soft dull wash, a plain hardly at all). Changes are eased in, so
	walking into a cave's mouth opens the echo over a moment, never at a step.
*/
class Reverb
{
public:
	struct Opts
	{
		const Efx &efx;
	};
	explicit Reverb(Opts o);
	Reverb(const Reverb &) = delete;
	Reverb &operator=(const Reverb &) = delete;
	~Reverb();

	// What each voice sends to (AL_AUXILIARY_SEND_FILTER).
	ALuint slot() const { return m_slot; }
	// What it's easing toward.
	void toward(const sound::space::Echo &echo) { m_target = echo; }
	// Each frame: eased a step toward it.
	void step(float dtime);

private:
	void apply();
	const Efx &m_efx;
	ALuint m_effect = 0, m_slot = 0;
	sound::space::Echo m_now{0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m_target = m_now, m_applied{-1, -1, -1, -1, -1, -1};
};

} // namespace audio
