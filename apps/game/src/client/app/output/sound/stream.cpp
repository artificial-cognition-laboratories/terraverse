// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/stream.h"
#include "src/client/app/output/sound/device.h"
#include <algorithm>
#include <cmath>

namespace audio {

Stream::Stream(Opts o) :
	bed({/* def */ o.def, /* rate */ RATE, /* seed */ o.seed}),
	m_rendered(2 * FRAMES),
	m_pcm(2 * FRAMES)
{
	alGenSources(1, &m_source);
	alSourcei(m_source, AL_SOURCE_RELATIVE, AL_TRUE); // with the listener, wherever they go
	alSource3f(m_source, AL_POSITION, 0, 0, 0);
	alSourcef(m_source, AL_ROLLOFF_FACTOR, 0);
	alGenBuffers(ALsizei(m_buffers.size()), m_buffers.data());
	for (const ALuint b : m_buffers)
		fill(b);
	alSourceQueueBuffers(m_source, ALsizei(m_buffers.size()), m_buffers.data());
	alSourcePlay(m_source);
	check("starting the bed");
}

Stream::~Stream()
{
	alSourceStop(m_source);
	alSourcei(m_source, AL_BUFFER, 0);
	alDeleteSources(1, &m_source);
	alDeleteBuffers(ALsizei(m_buffers.size()), m_buffers.data());
}

void Stream::feed()
{
	if (m_paused)
		return;
	ALint done = 0;
	alGetSourcei(m_source, AL_BUFFERS_PROCESSED, &done);
	for (ALint i = 0; i < done; i++) {
		ALuint b;
		alSourceUnqueueBuffers(m_source, 1, &b);
		fill(b);
		alSourceQueueBuffers(m_source, 1, &b);
	}
	ALint state;
	alGetSourcei(m_source, AL_SOURCE_STATE, &state);
	if (state != AL_PLAYING)
		alSourcePlay(m_source); // ran dry: a frame came late
	check("feeding the bed");
}

void Stream::pause(bool paused)
{
	m_paused = paused;
	if (paused)
		alSourcePause(m_source);
	else
		alSourcePlay(m_source);
}

void Stream::gain(float g)
{
	alSourcef(m_source, AL_GAIN, std::max(g, 0.0f));
}

void Stream::fill(ALuint buffer)
{
	bed.render(m_rendered);
	for (std::size_t i = 0; i < m_rendered.size(); i++)
		m_pcm[i] = std::int16_t(std::lround(std::clamp(m_rendered[i], -1.0f, 1.0f) * 32767.0f));
	alBufferData(buffer, AL_FORMAT_STEREO16, m_pcm.data(), ALsizei(m_pcm.size() * sizeof(std::int16_t)), RATE);
}

} // namespace audio
