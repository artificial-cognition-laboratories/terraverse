// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/output/sound/sound.h"
#include <string>
#include <unordered_map>

namespace audio { class Audio; }

/*
	Mods' sounds heard (a gun's report, a spell's cast): Luanti's sound interface, which the client's sound packets
	(TOCLIENT_PLAY_SOUND) and media still speak, answered by audio::Audio. Each sound the server sends
	("arms--sounds--pistol.2.ogg") is a take of its group ("arms--sounds--pistol"), and a sound played is one of its
	group's takes, placed where the server says, through the air as the world's sounds are. Without a sound device
	there's no Audio, and it plays nothing.

	TEMP(2026-12-22): one-shots only. Nothing sends a looped, faded, stopped or moving sound yet, so those are
	refused in the log rather than played wrong; they come when a mod first needs one.
*/
class MediaSounds final : public ISoundManager
{
public:
	struct Opts
	{
		audio::Audio *audio; // none: no sound device
	};
	explicit MediaSounds(Opts o);

	void step(f32) override {}
	void pauseAll() override {}  // (Audio pauses itself: Game tells it)
	void resumeAll() override {}
	void updateListener(const v3f &, const v3f &, const v3f &, const v3f &) override {} // (Audio's listener is Hearing's)
	void setListenerGain(f32) override {}

	bool loadSoundFile(const std::string &name, const std::string &filepath) override;
	bool loadSoundData(const std::string &name, std::string &&filedata) override;
	void addSoundToGroup(const std::string &sound_name, const std::string &group_name) override;

	void playSound(sound_handle_t id, const SoundSpec &spec) override;
	void playSoundAt(sound_handle_t id, const SoundSpec &spec, const v3f &pos, const v3f &vel) override;
	void stopSound(sound_handle_t) override {}
	void fadeSound(sound_handle_t, f32, f32) override {}
	void updateSoundPosVel(sound_handle_t, const v3f &, const v3f &) override {}
	void printPlayingSounds() override {}

private:
	void play(sound_handle_t id, const SoundSpec &spec, v3f at, bool own);

	audio::Audio *m_audio;
	std::unordered_map<std::string, std::string> m_waiting; // a sound's bytes, sent, till it's told its group
};
