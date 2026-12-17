// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/genes/genes.h"
#include <json/json.h>
#include <map>
#include <memory>
#include <string>

namespace lab::floragen {

/*
	The game's plant species, edited in the lab (sprints 176, 178): @terraverse/flora's species.json in the checkout,
	{ species: { name: lineage }, lab: { candidate: name } }, the whole of what the game grows. Each is listed with a
	thumbnail (the lab's, beside its favourites), opened onto the bench, saved back, made new from the bench or a
	favourite, renamed and removed. A species' lineage carries its name. The next world made grows the list as it is
	(a world that has a species grows its change in its land still to come; one removed, it grows no more of).
	Every change is written at once, whole; one refused changes nothing.
*/
class Game
{
public:
	struct Opts
	{
		std::string file;   // registry/mods/flora/server/species.json
		std::string thumbs; // its species' thumbnails, <name>.png (library/universe/worlds/gen/flora/floragen/lab/species)
	};
	// Throws std::runtime_error naming the file for one that can't be read.
	static std::unique_ptr<Game> boot(Opts opts);

	// Each, by name: { name, id, kind, family (or null), colours: { leaf, fruit, bloom }, thumb (a data: URL, or null), from
	// (the favourite it was added from, or null) }
	Json::Value list();
	// Its lineage. Throws std::invalid_argument for one there isn't.
	flora::Lineage lineageOf(const std::string &name) const;
	bool has(const std::string &name) const { return m_json["species"].isMember(name); }

	// `lineage` kept as the species `name`: a new one, or that one changed, its family kept. Throws
	// std::invalid_argument for a name that isn't one (lower-case letters and digits, a letter first) or a lineage that
	// isn't a whole species, std::runtime_error if the file can't be written.
	void save(const std::string &name, flora::Lineage lineage);
	// `name` (and `of`, if it has none yet) in the family of `of`: theirs, or `of`'s name (sprint 178: they grow
	// together in a world)
	void sibling(const std::string &name, const std::string &of);
	// Its family, if it has one
	std::string familyOf(const std::string &name) const;
	// A name for `lineage` as a new species: its own, or that with a number after it if it's taken
	std::string fresh(const flora::Lineage &lineage) const;
	// Called something else, its thumbnail with it; refused for a name taken
	void rename(const std::string &from, const std::string &to);
	void remove(const std::string &name);

	// The favourite `candidate` as a species: added (its own name, or a fresh one), or again, that species changed. Its
	// name.
	std::string add(const std::string &candidate, const flora::Lineage &lineage);
	// Each favourite added, by candidate: its species' id
	std::map<std::string, std::string> added() const;

	// Where its thumbnail goes (written by whoever draws it, then listed once it's there)
	std::string thumb(const std::string &name) const;
	void thumbed(const std::string &name) { m_thumbs.erase(name); }

private:
	Game(Opts opts, Json::Value json);
	void write(Json::Value next);
	const Json::Value &of(const std::string &name) const;

	Opts m_opts;
	Json::Value m_json;
	std::map<std::string, std::string> m_thumbs; // by name: its data: URL, read once
};

} // namespace lab::floragen
