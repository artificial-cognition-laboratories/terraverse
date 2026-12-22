// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/sound.h"
#include "src/client/app/output/sound/al.h"
#include <string>
#include <string_view>
#include <unordered_map>

namespace audio {

/*
	The sound store loaded (assets/sound, staged into the game's folder): its catalogue, and every grain decoded
	into an OpenAL buffer once, at start. Grains are short (a step is a third of a second), so all of them held
	is a few megabytes, and playing one never waits on a disk.
*/
class Bank
{
public:
	// The store in `dir`. Throws sound::SoundError for a store that isn't whole (a grain missing, not Ogg Vorbis,
	// not mono: a world sound is placed by OpenAL, which places only mono), audio::AudioError if OpenAL refuses.
	static Bank load(const std::string &dir);
	Bank(Bank &&o) noexcept;
	Bank &operator=(Bank &&) = delete;
	Bank(const Bank &) = delete;
	~Bank();

	const sound::Catalogue &catalogue() const { return m_catalogue; }
	// A set's gain and pitch, as tuned by ear (sound::Catalogue::tune).
	void tune(std::string_view event, std::string_view name, float gain, float pitch) { m_catalogue.tune(event, name, gain, pitch); }
	// The buffer a grain plays from (it's always there: load checked every one).
	ALuint buffer(const sound::Grain &grain) const { return m_buffers.at(grain.file); }
	// A grain's buffer by its store path, which may not be the store's (asked for by a person). Throws sound::SoundError.
	ALuint stored(const std::string &file) const;
	// A grain the store doesn't hold (a candidate not kept: the sound lab), by its path: decoded the first time it's
	// asked for, and held. Throws sound::SoundError as load does.
	ALuint loose(const std::string &path);
	// A mod's sound as the server sent it (Ogg Vorbis, mono), by its media name ("arms--sounds--pistol.1.ogg"):
	// decoded now, and held. Throws sound::SoundError as load does.
	void media(const std::string &name, const std::string &bytes);
	// That sound's buffer (it's always there: media() held it before its group was told of it).
	ALuint media(const std::string &name) const { return m_media.at(name); }
	// How much is held, for the log and the debugger's Memory tab.
	std::size_t bytes() const { return m_bytes; }

private:
	Bank(sound::Catalogue catalogue, std::unordered_map<std::string, ALuint> buffers, std::size_t bytes);
	sound::Catalogue m_catalogue;
	std::unordered_map<std::string, ALuint> m_buffers; // by grain file
	std::unordered_map<std::string, ALuint> m_loose;   // by path
	std::unordered_map<std::string, ALuint> m_media;   // a mod's sounds, by media name
	std::size_t m_bytes;
};

} // namespace audio
