// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/common/shelf.h"
#include "src/client/app/shell/lab/faunagen/bench.h"
#include "src/client/app/shell/lab/faunagen/sounds.h"
#include "src/client/app/shell/lab/faunagen/game.h"
#include "src/client/app/shell/lab/faunagen/view.h"
#include "src/client/app/shell/host/shell.h"
#include <deque>
#include <memory>
#include <optional>
#include <string>

namespace lab {

/*
	The faunagen lab (planning/sprint-175-faunagen-lab.md): finding creature
	species by eye. A creature (the bench's) moving as the game will move it,
	over the ground the page picks at the speed it asks; its neighbours
	moving beside it as thumbnails; and the favourites kept in the checkout
	(the shelf). The page lays the views out and sends the moves
	(faunagen.*, bridge/faunagen.ts); everything here answers them.
*/
class Faunagen : public Lab
{
public:
	struct Opts
	{
		shell::Shell &shell;
		std::string file; // candidates.json, in the checkout
		std::string game; // the game's creatures (@terraverse/fauna's creatures.json), in the checkout
		faunagen::Sounds::Opts sounds; // where its sounds are heard from (the sound store)
	};

	// Throws std::runtime_error for a candidates.json or creatures.json it can't read, sound::SoundError for a sound store.
	explicit Faunagen(Opts opts);
	void draw(const Frame &frame) override;
	bool mouse(const SEvent &event) override;

private:
	void verbs();
	void speciesVerbs(); // the game's creatures edited (species.cpp, sprint 177)
	// What a change to the game's creatures answers: the list, the bench's state (what's open on it), the favourites
	Json::Value answered();
	// the favourites as the page lists them: each its creature's id in `about.game`, if it's been added to the game
	Json::Value favourites();
	Json::Value state() const;
	void moved();
	void thumbnail(video::IVideoDriver *driver);
	void report(float dt);
	// Whose sounds the page hears: the creature open on the bench, else its preset's
	std::string caller() const;

	Opts m_opts;
	faunagen::Bench m_bench;
	std::unique_ptr<Shelf> m_shelf;
	faunagen::View m_main;
	std::deque<faunagen::View> m_near; // the bench's neighbours
	faunagen::Look m_look = faunagen::Look::Cubes;
	faunagen::View::Walk m_walk{ /* speed */ 0.4f, /* turn */ 0, /* ground */ faunagen::Ground::Flat };
	std::unique_ptr<faunagen::Game> m_game; // the game's creatures (sprint 177), edited here
	std::optional<std::string> m_editing;   // the creature open on the bench, what Save keeps it as
	// a favourite's or a creature's thumbnail, cut from the next frame drawn
	struct Thumb
	{
		enum class Of { Favourite, Species } of;
		std::string id; // a favourite's id, or a creature's name
	};
	std::optional<Thumb> m_thumb;
	faunagen::Sounds m_sounds; // its sounds, heard (the sounds row)
	float m_since = 0; // s since the page was last told how it's moving
	std::string m_told; // the gait, or how it's flying, the page last heard
	shell::Intents m_intents; // last: what it answers goes first
};

} // namespace lab
