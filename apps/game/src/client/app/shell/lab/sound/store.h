// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/sound.h"
#include <json/json.h>
#include <string>
#include <vector>

namespace lab::sound_lab {

/*
	The checkout's sound store as the sound lab edits it (planning/sprint-189-sound-lab.md): its sound.json kept as
	read, so saving a set's tuning changes only that (a sweep's records, each grain's "made", stay), and its beds.json.
	The candidates beside it: a sweep's cut grains not kept (.output/sound/candidates/<event>/<set>/<take>/<n>.ogg).
*/
class Store
{
public:
	struct Opts
	{
		std::string dir;        // the store: apps/game/assets/sound in the checkout
		std::string candidates; // .output/sound/candidates
		std::string library;    // .output/sound/library: recorded sounds gathered to listen to (bun sound:library)
	};
	// Throws sound::SoundError for a store that can't be read.
	explicit Store(Opts o);

	// Every set, as the page lists them: its matter, force, tuning and grains (with how each was made).
	Json::Value sets() const;
	// Every candidate, by the set it was swept for.
	Json::Value candidates() const;
	// Every sound in the library, by source and pack: each folder's library.json. Throws sound::SoundError for one
	// that isn't JSON.
	Json::Value library() const;
	// The set a store grain belongs to; none for one that isn't the store's.
	const ::sound::Set *setOf(const std::string &file) const;
	const ::sound::Catalogue &catalogue() const { return m_catalogue; }

	void tune(const std::string &event, const std::string &name, float gain, float pitch);
	const ::sound::bed::Def &bed() const { return m_bed; }
	void bed(const ::sound::bed::Def &def);

	// Since read or saved.
	bool changed() const { return m_changed; }
	// Writes sound.json (only what's tuned changed) and beds.json. Throws sound::SoundError if it can't.
	void save();
	const std::string &dir() const { return m_opts.dir; }

private:
	Opts m_opts;
	Json::Value m_json; // sound.json as read
	::sound::Catalogue m_catalogue;
	::sound::bed::Def m_bed;
	bool m_changed = false;
};

} // namespace lab::sound_lab
