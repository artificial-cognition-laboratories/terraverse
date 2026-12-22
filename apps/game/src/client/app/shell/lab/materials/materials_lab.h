// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/host/shell.h"
#include "library/universe/matter/look/look.h"
#include <json/json.h>
#include <memory>
#include <string>

namespace lab {

/*
	The materials lab (planning/sprint-192-materials.md): what a material looks like, painted from what it's
	made of, tuned by eye. The page holds the material being worked on (its minerals by share, grain, fabric
	and inclusions) and the painter's style, and asks for tiles as they change (materials.paint: pure, the
	library's look::paint); it shows them itself, as a tile, a wall and a cube, so nothing's drawn under it.
	★ keeps a material in look/lab/candidates.json; Save writes an ore or gem (a rock and its inclusions) into
	assets/matter/materials.json, and the style into looks.json, and the tables are read again.
*/
class MaterialsLab : public Lab
{
public:
	struct Opts
	{
		shell::Shell &shell;
		std::string file;   // the candidates, in the checkout
		std::string matter; // assets/matter, in the checkout
	};

	// Throws an err::Error for tables it can't read
	explicit MaterialsLab(Opts opts);
	void draw(const Frame &) override {}
	bool mouse(const SEvent &) override { return false; }

private:
	void verbs();
	Json::Value state() const;

	Opts m_opts;
	std::unique_ptr<look::Catalogue> m_catalogue; // read again after a save
	Json::Value m_candidates;
	shell::Intents m_intents; // last: what it answers goes first
};

} // namespace lab
