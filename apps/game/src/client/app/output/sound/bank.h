// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/catalogue.h"
#include "src/client/app/output/sound/al.h"
#include <string>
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
	// The buffer a grain plays from (it's always there: load checked every one).
	ALuint buffer(const sound::Grain &grain) const { return m_buffers.at(grain.file); }
	// How much is held, for the log and the debugger's Memory tab.
	std::size_t bytes() const { return m_bytes; }

private:
	Bank(sound::Catalogue catalogue, std::unordered_map<std::string, ALuint> buffers, std::size_t bytes);
	sound::Catalogue m_catalogue;
	std::unordered_map<std::string, ALuint> m_buffers; // by grain file
	std::size_t m_bytes;
};

} // namespace audio
