// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/faunagen/specimen.h"
#include <json/json.h>
#include <map>
#include <memory>
#include <string>

namespace lab::faunagen {

/*
	The game's creatures, edited in the lab (sprint 177): @terraverse/fauna's creatures.json in the checkout,
	{ creatures: { name: specimen }, lab: { favourite: name } }, the whole of what the game has. Each is listed with a
	thumbnail (the lab's, beside its favourites), opened onto the bench, saved back, made new from the bench or a
	favourite, renamed and removed. The next world started has the list as it is (its creatures of a species changed
	are changed; of one removed, gone). Every change is written at once, whole; one refused changes nothing.
*/
class Game
{
public:
	struct Opts
	{
		std::string file;   // registry/mods/fauna/server/creatures.json
		std::string thumbs; // its species' thumbnails, <name>.png (library/universe/entities/fauna/faunagen/lab/species)
	};
	// Throws std::runtime_error naming the file for one that can't be read.
	static std::unique_ptr<Game> boot(Opts opts);

	// Each, by name: { name, id, plan, preset, temper, colours: { back, belly }, thumb (a data: URL, or null), from (the favourite
	// it was added from, or null) }
	Json::Value list();
	// Its specimen. Throws std::invalid_argument for one there isn't.
	Specimen specimenOf(const std::string &name) const;
	bool has(const std::string &name) const { return m_json["creatures"].isMember(name); }

	// `specimen` kept as the species `name`: a new one, or that one changed. Throws std::invalid_argument for a name
	// that isn't one (lower-case letters, digits and _, a letter first), std::runtime_error if it can't be written.
	void save(const std::string &name, const Specimen &specimen);
	// A name for `specimen` as a new species: its preset's, or that with a number after it if it's taken
	std::string fresh(const Specimen &specimen) const;
	// Called something else, its thumbnail with it; refused for a name taken
	void rename(const std::string &from, const std::string &to);
	void remove(const std::string &name);
	// How it meets a player (calm, shy, hostile: the game's temper.h); kept as the bench changes it. Throws
	// std::invalid_argument for one there isn't.
	void temper(const std::string &name, const std::string &temper);

	// The favourite `candidate` as a species: added (a fresh name), or again, that species changed. Its name.
	std::string add(const std::string &candidate, const Specimen &specimen);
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

} // namespace lab::faunagen
