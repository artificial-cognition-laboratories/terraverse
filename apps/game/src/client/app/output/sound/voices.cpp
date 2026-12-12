// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/voices.h"
#include <algorithm>

namespace audio {

namespace {
// OpenAL is right-handed; the world's nodes are left-handed: x mirrored.
v3f toAl(v3f p)
{
	return {-p.X, p.Y, p.Z};
}
} // namespace

Voices::Voices(Opts o) :
	m_device(o.device)
{
	m_slots.resize(o.count);
	for (Slot &s : m_slots) {
		alGenSources(1, &s.source);
		alSourcef(s.source, AL_REFERENCE_DISTANCE, 1.0f); // full volume within a metre, 1/d past it
		s.filter = 0;
#if TERRA_EFX
		if (const Efx *efx = m_device.efx()) {
			efx->genFilters(1, &s.filter);
			efx->filteri(s.filter, AL_FILTER_TYPE, AL_FILTER_LOWPASS);
			if (o.send)
				alSource3i(s.source, AL_AUXILIARY_SEND_FILTER, static_cast<ALint>(o.send), 0, AL_FILTER_NULL);
		}
#endif
		s.began = 0;
	}
	check("making the voices");
}

Voices::~Voices()
{
	for (Slot &s : m_slots) {
		alSourceStop(s.source);
		alDeleteSources(1, &s.source);
#if TERRA_EFX
		if (s.filter)
			m_device.efx()->deleteFilters(1, &s.filter);
#endif
	}
}

void Voices::start(const Start &st)
{
	// a free one, or the oldest
	Slot *slot = nullptr;
	for (Slot &s : m_slots) {
		ALint state;
		alGetSourcei(s.source, AL_SOURCE_STATE, &state);
		if (state != AL_PLAYING && state != AL_PAUSED) {
			slot = &s;
			break;
		}
	}
	if (!slot)
		slot = &*std::min_element(m_slots.begin(), m_slots.end(), [](const Slot &a, const Slot &b) { return a.began < b.began; });
	const ALuint src = slot->source;
	alSourceStop(src);
	alSourcei(src, AL_BUFFER, static_cast<ALint>(st.buffer));
	const v3f at = toAl(st.at);
	alSource3f(src, AL_POSITION, at.X, at.Y, at.Z);
	alSourcef(src, AL_GAIN, std::max(st.voice.gain, 0.0f));
	alSourcef(src, AL_PITCH, std::clamp(st.voice.pitch, 0.5f, 2.0f));
#if TERRA_EFX
	if (slot->filter) {
		m_device.efx()->filterf(slot->filter, AL_LOWPASS_GAIN, 1.0f);
		m_device.efx()->filterf(slot->filter, AL_LOWPASS_GAINHF, std::clamp(st.voice.highs, 0.0f, 1.0f));
		alSourcei(src, AL_DIRECT_FILTER, static_cast<ALint>(slot->filter));
	}
#endif
	alSourcePlay(src);
	slot->began = ++m_count;
	check("starting a voice");
}

void Voices::pause(bool paused)
{
	for (Slot &s : m_slots) {
		ALint state;
		alGetSourcei(s.source, AL_SOURCE_STATE, &state);
		if (paused && state == AL_PLAYING)
			alSourcePause(s.source);
		else if (!paused && state == AL_PAUSED)
			alSourcePlay(s.source);
	}
}

} // namespace audio
