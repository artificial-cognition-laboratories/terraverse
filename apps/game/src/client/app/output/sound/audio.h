// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/render/sound/sound.h"
#include "src/client/app/output/sound/bank.h"
#include "src/client/app/output/sound/device.h"
#include "src/client/app/output/sound/reverb.h"
#include "src/client/app/output/sound/stream.h"
#include "src/client/app/output/sound/voices.h"
#include <map>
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
		Into into = {};
	};
	// Throws sound::SoundError for a store that isn't whole (its sound.json, beds.json or a grain) (the install is broken: the game won't start), and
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
	// The next `frames` of what it'd hear, for one booted into a loopback (Device::render).
	void render(short *out, int frames) const { m_device.render(out, frames); }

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
	// What was played: the set the store found and its grain; none for nothing.
	struct Played
	{
		const sound::Set *set;
		const sound::Grain *grain;
	};
	Played play(const Play &p);

	// The bed under everything (wind and leaves): what shapes it now, eased in.
	void bed(const sound::bed::Scene &scene);
	// What it sounds like (the store's beds.json, as the sound lab edits it).
	void bed(const sound::bed::Def &def);
	sound::bed::Heard bedHeard() const;

	// A set's gain and pitch, as tuned by ear. Throws sound::SoundError for no such set.
	void tune(std::string_view event, std::string_view name, float gain, float pitch);

	// One file heard as a grain is (the sound lab): a store's grain by its store path, or any Ogg Vorbis mono
	// file by its own. Throws sound::SoundError for one that can't be read.
	struct Audition
	{
		std::string file;
		bool stored;     // file is a store path (step/grass/3.ogg), else a path on disk
		v3f at;
		sound::Voice voice;
	};
	void audition(const Audition &a);

	// A mod's sound, as the server sent it: `file` ("arms--sounds--pistol.2.ogg", Ogg Vorbis, mono) one take of the
	// group `group` ("arms--sounds--pistol"), each played in turn as the store's sets are. Throws sound::SoundError
	// for one that can't be played.
	void media(const std::string &file, const std::string &group, const std::string &bytes);
	// A mod's sound played (a gun's report, a spell's cast): one of its group's takes, any but the last, varied a
	// little, at `at` (nodes) through the air; `own`: the listener's own, heard where they are. A group with a slash
	// is the store's own set by event/name instead (hurt/zombie: what the server's creatures say). None for a group
	// no take of which was sent, nor a set the store hasn't (said once in the log).
	struct Cue
	{
		std::string_view group;
		v3f at;
		float gain = 1, pitch = 1; // as the mod asked
		bool own = false;
	};
	void cue(const Cue &c);

private:
	Audio(Device device, Bank bank, const sound::bed::Def &bed);
	Device m_device;
	Bank m_bank;
	std::unique_ptr<Reverb> m_reverb; // none without EFX
	Voices m_voices;
	sound::Picker m_picker;
	Stream m_bed;
	v3f m_ear;
	float m_effects = 1;
	std::set<std::string> m_unheard; // event/hold pairs the store has nothing for, and mods' unsent groups: said once each
	std::map<std::string, sound::Set, std::less<>> m_mods; // mods' sounds by group, each take a grain named by its media
};

} // namespace audio
