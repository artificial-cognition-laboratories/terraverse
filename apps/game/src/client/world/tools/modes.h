// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <json/json.h>
#include <optional>
#include <string>
#include <vector>

class Client;
namespace shell { class Ui; }

/*
	A tool's modes (sprint 165): what the held tool does, picked from the
	minibar over its hotbar slot (the page's Minibar.vue): Alt and the wheel
	step through them, Alt and a number picks one. The modes and which is
	chosen are the server's: a cutting tool's cuts are the UI value "cut"
	(server/game/cut), whole blocks first. A choice is asked for here and
	shown once the server says so; nothing is predicted.
*/
namespace tools {

class Modes
{
public:
	struct Opts
	{
		Client *client;
		const shell::Ui &ui;
	};
	explicit Modes(const Opts &opts) : m_opts(opts) {}

	// The next (`dir` < 0, as the wheel turns down) or previous mode asked for, wrapping round.
	// False if what's held has none.
	bool step(s32 dir);
	// The mode `index` (from 0) asked for. False if what's held has none, or not that many.
	bool pick(size_t index);

private:
	// What's held offers: the UI event a choice is sent as, each mode's payload, and which is chosen.
	struct List
	{
		std::string event;
		std::vector<Json::Value> payloads;
		size_t chosen;
	};
	std::optional<List> list() const;
	void ask(const List &list, size_t index);

	Opts m_opts;
};

} // namespace tools
