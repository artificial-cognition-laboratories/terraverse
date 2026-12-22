// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/herbgen/meadow.h"
#include "src/client/app/shell/host/shell.h"
#include <json/json.h>
#include <string>
#include <vector>

namespace lab {

/*
	The herbgen lab (planning/sprint-193-herbs.md): the small plants of the quarter grid, found and tuned by eye.
	The page holds the herb being worked on (its genes) and shows each stage's sprite itself, crisp, as the painter
	draws it (herbgen.paint); under the page the engine draws it as the game does (the meadow: one plant, a field of
	them, or a row of each stage). Save writes the herb into assets/world/herbs.json, over its old self or after the
	rest, and bakes the herbs into crops.json and the textures, so the game has it once it's staged again.
*/
class HerbgenLab : public Lab
{
public:
	struct Opts
	{
		shell::Shell &shell;
		std::string file;     // assets/world/herbs.json, in the checkout
		std::string crops;    // assets/world/crops.json, in the checkout
		std::string textures; // registry/textures/base/herbs, in the checkout
	};

	// Throws an err::Error for a herbs.json it can't read
	explicit HerbgenLab(Opts opts);
	void draw(const Frame &frame) override;
	bool mouse(const SEvent &event) override;

private:
	void verbs();
	Json::Value state() const;
	void save(const ::herbgen::Herb &h);

	Opts m_opts;
	Json::Value m_table; // herbs.json as read, its note and its herbs
	std::vector<::herbgen::Herb> m_herbs;
	herbgen::Meadow m_meadow;
	shell::Intents m_intents; // last: what it answers goes first
};

} // namespace lab
