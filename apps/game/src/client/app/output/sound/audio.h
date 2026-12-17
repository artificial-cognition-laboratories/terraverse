// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/render/sound/catalogue.h"
#include "library/render/sound/pick.h"
#include "src/client/app/output/sound/bank.h"
#include "src/client/app/output/sound/device.h"
#include "src/client/app/output/sound/reverb.h"
#include "src/client/app/output/sound/voices.h"
#include <memory>
#include <set>
#include <string>
#include <string_view>

class Settings;

/*
	What the player hears (sprint 163): the world's sounds, each an event on what it happened to, placed where it
	happened. library/render/sound decides which grain and how it's shaped; this plays it through OpenAL. The door to
	client/app/output/sound: Game holds one, and tells it where the listener is, how loud, and what happened.
*/
namespace audio {

// The settings' levels, as heard: master (and unfocused, and muted) over everything, effects over the world's.
struct Volume
{
	float master, effects;
	static Volume of(const Settings &settings, bool focused);
};

// sound_hrtf: auto, on or off. Throws AudioError for anything else.
Hrtf hrtfOf(const Settings &settings);

class Audio
{
public:
	struct Opts
	{
		std::string store; // the sound store's folder (games/<game>/sound)
		Hrtf hrtf;         // sound_hrtf
	};
	// Throws sound::SoundError for a store that isn't whole (the install is broken: the game won't start), and
	// AudioError when there's no sound device to play on (the game goes on, silent, and says so).
	static std::unique_ptr<Audio> boot(Opts o);

	// Each frame: where the listener is (nodes), how they're moving, which way they face.
	struct Listener
	{
		v3f at, velocity, facing, up;
	};
	void listen(const Listener &l, float dtime);
	// What's around the listener, as the rays out from them found it (client/world/player/surroundings): how it
	// echoes, eased in.
	void surroundings(const sound::space::Echo &echo);
	void volume(const Volume &v);
	void pause(bool paused);

	// Something happened: `event` (step, land, dig, chop, fall) to what's made of `matter`, at `at`, with `force`
	// (1: an ordinary blow, a walking step; 4: four times its energy; the store's takes nearest it are played). `own`: the listener's own (their feet, their hands), heard
	// through their body whatever the air.
	struct Play
	{
		std::string_view event;
		sound::Matter matter;
		v3f at;
		float force;
		bool own;
	};
	void play(const Play &p);

private:
	Audio(Device device, Bank bank);
	Device m_device;
	Bank m_bank;
	std::unique_ptr<Reverb> m_reverb; // none without EFX
	Voices m_voices;
	sound::Picker m_picker;
	v3f m_ear;
	float m_effects = 1;
	std::set<std::string> m_unheard; // event/hold pairs the store has nothing for: said once each
};

} // namespace audio
