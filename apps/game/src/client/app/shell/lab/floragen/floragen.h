// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/floragen/bench.h"
#include "src/client/app/shell/lab/floragen/grower.h"
#include "src/client/app/shell/lab/floragen/game.h"
#include "src/client/app/shell/lab/common/shelf.h"
#include "src/client/app/shell/lab/floragen/view.h"
#include "src/client/app/shell/host/shell.h"
#include <deque>
#include <memory>
#include <optional>
#include <string>

namespace lab {

/*
	The floragen lab (planning/sprint-173-floragen-lab.md): finding plant
	species by eye. A plant (the bench's) drawn as the game draws it, its
	neighbours and its spread across sites as thumbnails, and the
	favourites kept in the checkout (the shelf). The page lays the views out
	and sends the moves (floragen.*, bridge/types.ts); everything here
	answers them.
*/
class Floragen : public Lab
{
public:
	struct Opts
	{
		shell::Shell &shell;
		std::string file; // candidates.json, in the checkout
		std::string game; // the game's plant species (@terraverse/flora's species.json), in the checkout
	};

	// Throws std::runtime_error for a candidates.json it can't read.
	explicit Floragen(Opts opts);
	void draw(const Frame &frame) override;
	bool mouse(const SEvent &event) override;

private:
	// what each view shows, and its hash (worked out once a move, not each frame)
	struct Slot
	{
		floragen::Specimen specimen;
		uint64_t hash;
	};
	void verbs();
	void speciesVerbs(); // the game's species edited (species.cpp, sprint 178)
	Json::Value state() const;
	// What a change to the game's species answers: the list, the bench's state (what's open on it), the favourites
	Json::Value answered();
	// the favourites as the page lists them: each its species' id in `about.game`, if it's been added to the game
	Json::Value favourites();
	void moved();
	void thumbnail(video::IVideoDriver *driver);

	Opts m_opts;
	floragen::Grower m_grower;
	floragen::Bench m_bench;
	std::unique_ptr<Shelf> m_shelf;
	std::unique_ptr<floragen::Game> m_game; // the game's species (sprint 176), edited here (sprint 178)
	std::optional<std::string> m_editing;   // the species open on the bench, what Save keeps it as
	floragen::View m_main;
	std::deque<floragen::View> m_near, m_spread; // the bench's neighbours, its spread
	std::vector<Slot> m_slots;                   // main, then neighbours, then spread
	floragen::Look m_look = floragen::Look::Game;
	int m_size = 0;                              // its size class (SIZES)
	// a favourite whose thumbnail is cut from the next frame that shows it (by its hash): if the bench moves on first, none
	struct Thumb
	{
		enum class Of : uint8_t { Favourite, Species } of;
		std::string id; // a favourite's id, or a species' name
		uint64_t hash;
	};
	std::optional<Thumb> m_thumb;
	std::shared_ptr<const floragen::Plant> m_drawn; // the main view's, last told the page
	shell::Intents m_intents;                    // last: what it answers goes first
};

} // namespace lab
