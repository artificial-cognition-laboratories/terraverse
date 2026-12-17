// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/host/shell.h"
#include "src/client/app/shell/lab/terragen/readout.h"
#include "src/client/app/shell/lab/terragen/stages.h"
#include "src/client/views/planetarium/planetarium.h"
#include <mutex>
#include <optional>

namespace lab {

/*
	Asking the terragen lab's land why (sprint 180, step 3): the page's verbs for what's under the mouse and along a
	line, answered from the world the planet shows (Readout). lab.pick finds the place under a page pixel (the
	planet's, on the main thread); lab.read and lab.profile read the land there on the bridge's worker. A profile's
	line is drawn on the land (the planet's path), as tall as it's drawn.

	The world shown is told it on the main thread (shown()) and read on the worker, behind a lock; the line too,
	made on the worker and taken onto the planet on the main thread (frame()).
*/
class Inspect
{
public:
	struct Opts
	{
		shell::Shell &shell;
	};
	explicit Inspect(Opts opts);

	// The world the planet's showing now: its code, and the tuning it's made with (its parts as shown)
	void shown(const std::string &code, std::shared_ptr<const terragen::tuning::Tuning> tuning);
	// The land drawn this many times as tall (a profile's line stands on it)
	void lift(double lift) { m_lift = lift; }
	// Once a frame, on the main thread: where the mouse is (window pixels), and a profile's line onto the planet
	void frame(v2s32 pointer);

private:
	Json::Value read(const Json::Value &intent);
	Json::Value profile(const Json::Value &intent);
	terragen::WorldCode code();

	Opts m_opts;
	Readout m_readout;
	Stages m_stages; // the grid's making, stage by stage
	std::mutex m_lock; // what's below, the main thread's and the worker's
	std::string m_code;
	std::shared_ptr<const terragen::tuning::Tuning> m_tuning;
	double m_lift = 1;
	v2s32 m_pointer; // (the main thread's alone)
	std::optional<std::optional<planetarium::Planetarium::Path>> m_line; // a line made, not yet on the planet
	shell::Intents m_intents; // last: what it answers goes first
};

} // namespace lab
