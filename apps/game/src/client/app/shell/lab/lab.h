// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>

class MyEventReceiver;
class RenderingEngine;
namespace shell { class Shell; }

/*
	A lab (planning/sprint-172-terragen-lab.md): a dev client for tuning a
	library's constants by eye. `terraverse --lab terragen` runs the window
	with the lab's page (lab.html#terragen) over the planetarium, no menu and
	no world; `bun dev:terragen` runs it against the dev server. Each lab is
	a page and an answerer: its knobs (knobs.h, the same for all) and what it
	shows them on. A lab edits its library's tuning.json in the checkout.
*/
namespace lab {

// A lab live in the window: its verbs answered and what it shows served,
// till it's let go. One for each library that has a lab.
class Lab
{
public:
	virtual ~Lab() = default;
};

struct Opts
{
	shell::Shell &shell;
	RenderingEngine *engine;
	MyEventReceiver &receiver; // the window's input: the planet takes what the page doesn't
};

// The lab called `name`, in this window till it closes. Throws
// std::runtime_error for no such lab, or a build that isn't a checkout's.
void run(const std::string &name, const Opts &opts);

// Its page, beside the game's
std::string page(const std::string &url, const std::string &name);

// The checkout's file the lab called `name` tunes, and saves into. Throws
// std::runtime_error for no such lab, or a build that isn't a checkout's.
std::string file(const std::string &name);

} // namespace lab
