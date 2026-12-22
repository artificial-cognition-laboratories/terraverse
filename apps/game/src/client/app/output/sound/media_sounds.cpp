// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/media_sounds.h"
#include "src/client/app/output/sound/audio.h"
#include "src/engine/build/define/content/sound_spec.h"
#include "src/engine/platform/system/log.h"

MediaSounds::MediaSounds(Opts o) :
	m_audio(o.audio)
{}

bool MediaSounds::loadSoundFile(const std::string &name, const std::string &filepath)
{
	errorstream << "Audio: " << name << " asked for from a file (" << filepath << "): only sent sounds are played" << std::endl;
	return false;
}

bool MediaSounds::loadSoundData(const std::string &name, std::string &&filedata)
{
	if (m_audio)
		m_waiting[name] = std::move(filedata);
	return true;
}

void MediaSounds::addSoundToGroup(const std::string &sound_name, const std::string &group_name)
{
	const auto it = m_waiting.find(sound_name);
	if (it == m_waiting.end())
		return; // (no sound device: nothing was kept)
	try {
		m_audio->media(sound_name, group_name, it->second);
	} catch (const sound::SoundError &e) {
		errorstream << "Audio: a mod's sound can't be played: " << e.what() << std::endl;
	}
	m_waiting.erase(it);
}

void MediaSounds::playSound(sound_handle_t id, const SoundSpec &spec)
{
	play(id, spec, v3f(0), /* own */ true);
}

void MediaSounds::playSoundAt(sound_handle_t id, const SoundSpec &spec, const v3f &pos, const v3f &)
{
	play(id, spec, pos, /* own */ false);
}

void MediaSounds::play(sound_handle_t id, const SoundSpec &spec, v3f at, bool own)
{
	if (spec.loop || spec.fade != 0)
		errorstream << "Audio: " << spec.name << " was asked for looped or faded, which isn't played yet: once, as it is" << std::endl;
	if (m_audio && !spec.name.empty())
		m_audio->cue({.group = spec.name, .at = at, .gain = spec.gain, .pitch = spec.pitch, .own = own});
	reportRemovedSound(id); // (a one-shot: done with, as far as the server's concerned)
}
