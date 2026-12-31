// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "src/client/app/output/sound/audio.h"
#include "src/client/world/player/footfalls.h"
#include "src/client/world/player/handwork.h"
#include "src/client/world/player/surroundings.h"
#include <memory>
#include <optional>
#include <string>

namespace figure { class Posing; }
class Map;
class NodeDefManager;

/*
	What the player hears of the world (sprint 163): their own steps and landings, what their hands strike, and the
	place around them, how it echoes. Game holds one, and tells it each frame where the player is.
*/
class Hearing
{
public:
	struct Opts
	{
		std::string store; // the sound store's folder (games/<game>/sound)
		audio::Hrtf hrtf;
		const NodeDefManager &nodes;
		audio::Into into = {}; // the system's output, unless it's a body's ears
	};
	// Throws sound::SoundError for a store that isn't whole, audio::AudioError for no sound device (Audio::boot).
	static std::unique_ptr<Hearing> boot(Opts o);

	struct Frame
	{
		Map &map;
		v3f ear, velocity, facing, up;  // the listener (nodes, nodes/s)
		const figure::Posing *posing;   // the player's figure as posed this frame; none while it has none
		v3f feet;                       // where they stand (nodes)
		v3s16 under;                    // the node they stand on
		v3f moving;                     // how they're going (nodes/s)
		std::optional<v2f> wind;        // m/s east and north where they stand, as the weather says; none: no weather
		audio::Volume volume;
		float dtime;
	};
	void update(const Frame &f);

	const std::unique_ptr<audio::Audio> audio;
	Footfalls footfalls;
	Handwork handwork;
	Surroundings surroundings;

private:
	Hearing(std::unique_ptr<audio::Audio> a, const NodeDefManager &nodes);
	sound::space::Around m_around{0, 1}; // as the rays last found it
};
