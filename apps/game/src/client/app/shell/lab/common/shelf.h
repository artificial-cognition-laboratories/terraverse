// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <functional>
#include <map>
#include <memory>
#include <string>

namespace lab {

/*
	A lab's favourites: candidates.json in the checkout, each a specimen
	(whatever the lab makes one of, as JSON) with a note, when it was saved
	and what the lab says about it at a glance (`about`), and a thumbnail
	beside it (thumbs/<id>.png). Claude reads the file to make species of
	them. Every change is written at once, whole. The lab says what a
	specimen is; this keeps them.
*/
class Shelf
{
public:
	struct Opts
	{
		std::string file; // candidates.json
		// Throws std::runtime_error for a specimen that isn't one of the lab's.
		std::function<void(const Json::Value &specimen)> check;
	};
	// Throws std::runtime_error naming the file for one that can't be read, or a candidate in it that isn't one.
	static std::unique_ptr<Shelf> boot(Opts opts);

	// Each: { id, note, saved, about, thumb (a data: URL, or null) }
	Json::Value list();
	// Its id. Throws std::runtime_error if the file can't be written.
	std::string add(const Json::Value &specimen, const std::string &note, const Json::Value &about);
	// Where its thumbnail goes (written by whoever draws it, then shown once it's there).
	std::string thumb(const std::string &id) const;
	void thumbed(const std::string &id) { m_thumbs.erase(id); }
	// Each throws std::invalid_argument for no such candidate.
	void note(const std::string &id, const std::string &text);
	void remove(const std::string &id);
	const Json::Value &specimen(const std::string &id) const;
	// As the file has it: what copy puts on the clipboard.
	const Json::Value &entry(const std::string &id) const;

private:
	Shelf(Opts opts, Json::Value json);
	Json::Value &find(const std::string &id);
	const Json::Value &find(const std::string &id) const;
	void write();

	Opts m_opts;
	Json::Value m_json;
	std::map<std::string, std::string> m_thumbs; // by id: its data: URL, read once
};

} // namespace lab
