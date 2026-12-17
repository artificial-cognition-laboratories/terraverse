// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/render/sound/voice.h"
#include "src/client/app/output/sound/device.h"
#include <cstdint>
#include <vector>

namespace audio {

/*
	The sources sounds play through: a fixed pool, each with its own low-pass filter (where the device has EFX), so
	a voice can be muffled by what's between and the air it crosses, and each sending to the surroundings' reverb.
	Full, the oldest gives way.
*/
class Voices
{
public:
	struct Opts
	{
		const Device &device;
		int count;   // how many play at once
		ALuint send; // the reverb's slot each sends to (Reverb::slot), 0 for none
	};
	explicit Voices(Opts o);
	Voices(const Voices &) = delete;
	Voices &operator=(const Voices &) = delete;
	~Voices();

	struct Start
	{
		ALuint buffer;
		v3f at;             // in the world (nodes)
		sound::Voice voice; // gain, pitch, highs: everything that shapes it, multiplied out
	};
	void start(const Start &s);
	void pause(bool paused);

private:
	struct Slot
	{
		ALuint source;
		ALuint filter; // 0 where the device has no EFX
		std::uint64_t began;
	};
	const Device &m_device;
	std::vector<Slot> m_slots;
	std::uint64_t m_count = 0; // voices started, for which is oldest
};

} // namespace audio
