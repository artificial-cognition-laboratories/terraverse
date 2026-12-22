// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/platform/base/config.h"
#include <json/json.h>
#include <memory>
#include <optional>
#include <string>
#if USE_SOUND
#include "library/render/sound/sound.h"
#include "src/client/app/output/sound/audio.h"
#endif

namespace lab::faunagen {

/*
	A creature's sounds, heard in the faunagen lab: the sound store's sets for it (call/<name>, hurt/<name>,
	death/<name>, attack/<name>; and a bird's wings, flap/<small|medium|large> by its weight), made by
	bun sweep:sound. Each grain is played once through the real audio::Audio a couple of metres before the
	listener, as the game would play it, with its set's gain and pitch. With no sound device, or a build without
	sound, it says why, and plays nothing.
*/
class Sounds
{
public:
	struct Opts
	{
		std::string store; // the checkout's apps/game/assets/sound
#if USE_SOUND
		audio::Hrtf hrtf;
#endif
	};
	// Throws sound::SoundError for a store that can't be read; no sound device is a silence, said by `silent`
	explicit Sounds(Opts opts);

	// The listener, each frame.
	void step(float dt);
	// What the page shows for the creature `name` (`wings`: its weight, kg, if it flies): each of its sets
	// ({event, set, grains: [{file, seconds}]}, every event in order, empty where the store has none), and why
	// nothing's heard, if it isn't.
	Json::Value of(const std::string &name, std::optional<float> wings) const;
	// A grain heard: a file of the store's set `event`/`set`. Throws std::invalid_argument for one that isn't.
	void play(const std::string &event, const std::string &set, const std::string &file);

private:
#if USE_SOUND
	sound::Catalogue m_catalogue;
	std::unique_ptr<audio::Audio> m_audio; // none: no sound device (m_silent says)
#endif
	std::string m_silent; // why nothing's heard, or empty
};

} // namespace lab::faunagen
