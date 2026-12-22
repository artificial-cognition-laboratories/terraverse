// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/sound.h"
#include "src/client/app/output/sound/al.h"
#include <array>
#include <cstdint>
#include <vector>

namespace audio {

/*
	The bed, heard (sprint 189): one stereo source, never placed (it's all round the listener), fed from a
	sound::bed::Bed through a few short buffers, each refilled as it's played out. A frame that comes late lets the
	source run dry; the next starts it again.
*/
class Stream
{
public:
	struct Opts
	{
		sound::bed::Def def;
		std::uint32_t seed;
	};
	explicit Stream(Opts o);
	Stream(const Stream &) = delete;
	Stream &operator=(const Stream &) = delete;
	~Stream();

	// Each frame: the buffers played out, filled again.
	void feed();
	void pause(bool paused);
	void gain(float g);

	sound::bed::Bed bed;

private:
	void fill(ALuint buffer);
	static constexpr int RATE = 48000;
	static constexpr int FRAMES = 2048; // a buffer: about 43 ms
	ALuint m_source = 0;
	std::array<ALuint, 4> m_buffers{};
	std::vector<float> m_rendered;
	std::vector<std::int16_t> m_pcm;
	bool m_paused = false;
};

} // namespace audio
