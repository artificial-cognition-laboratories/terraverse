// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/knobs.h"
#include "src/client/app/shell/bridge/bodies.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/shell/lab/tables.h"
#include "src/client/app/shell/lab/terragen/inspect.h"
#include <memory>
#include <string>

namespace lab {

/*
	The terragen lab: the window's planet is the world a code makes with the
	knobs as tuned, made again as they change (the old one on screen till the
	new one's built). The page asks for the planet as { code, tuned }, `tuned`
	the knobs' revision, so a change is a new body to show.
*/
class Terragen : public Lab
{
public:
	struct Opts
	{
		shell::Shell &shell;
		std::string file; // terragen's tuning.json, in the checkout
	};

	// Throws std::runtime_error for a tuning.json it can't read.
	explicit Terragen(Opts opts);
	~Terragen() override;
	void draw(const Frame &frame) override;
	bool mouse(const SEvent &event) override;

private:
	Opts m_opts;
	std::unique_ptr<Knobs<TerragenTable>> m_knobs;
	shell::Bodies m_bodies;
	Inspect m_inspect; // what's under the mouse, and along a line
	shell::Intents m_intents; // last: what it answers goes first
};

} // namespace lab
