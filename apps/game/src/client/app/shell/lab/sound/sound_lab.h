// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/sound/store.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/output/sound/audio.h"
#include <memory>
#include <string>

namespace lab {

/*
	The sound lab (planning/sprint-189-sound-lab.md): any sound heard as the game plays it, through the real
	audio::Audio (its voices, filters and reverb), never the page. The store's sets and grains and the candidates
	beside them, each played from a source placed about the listener, somewhere (a made-up place, echoing as
	sound::space finds it); an event fired at a walking pace as the game fires it, so a set's takes are heard
	following one another; a set's gain and pitch tuned; the bed (wind and leaves) under it, its scene by slider and
	its definition edited as JSON. Save writes the store's sound.json and beds.json in the checkout. The page sends
	the moves (sound.*, bridge/sound.ts); this answers them, and says a few times a second what's heard.
*/
class SoundLab : public Lab
{
public:
	struct Opts
	{
		shell::Shell &shell;
		std::string store;      // the checkout's apps/game/assets/sound
		std::string candidates; // .output/sound/candidates
		std::string library;    // .output/sound/library
		audio::Hrtf hrtf;
	};
	// Throws sound::SoundError for a store that can't be read, audio::AudioError for no sound device
	explicit SoundLab(Opts opts);
	void draw(const Frame &frame) override;
	bool mouse(const SEvent &event) override;

	// How fast an event's fired, as a body's feet would: still (once a click), or at a pace
	enum class Pace { Still, Sneak, Walk, Run };

private:
	void verbs();
	Json::Value state() const;
	// The listener where they stand, the reverb as the place echoes, the bed's scene
	void where();
	// Where the source is: at its distance and way about the listener (on the ground before them)
	v3f source() const;
	void walk(float dt);
	void report(float dt);
	void played(const audio::Audio::Played &p);

	Opts m_opts;
	sound_lab::Store m_store;
	std::unique_ptr<audio::Audio> m_audio;
	sound::space::places::Place m_place = sound::space::places::Place::PLAIN;
	float m_distance = 2; // m
	float m_angle = 0;    // rad, about the listener: 0 ahead, a quarter turn to their left
	sound::bed::Scene m_bed;
	Pace m_pace = Pace::Still;
	std::string m_walking; // the set fired at the pace: event/name
	float m_clock = 0;     // s since it last fired
	float m_since = 0;     // s since the page was last told
	std::string m_played;  // what was heard last
	shell::Intents m_intents; // last: what it answers goes first
};

} // namespace lab
