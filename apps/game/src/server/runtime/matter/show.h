// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

class PlayerSAO;
class Server;

// The world's matter shown to its players (was the showing half of terraStepMatter): each player told
// the reactions they've seen near them, for the wiki, kept in their meta; flames, smoke and sparks drawn
// round them as particles. The matter itself is the engine's (engine/runtime/sim/rules/matter.h).
class MatterShow
{
public:
	struct Opts
	{
		Server &server;
	};
	explicit MatterShow(Opts o);

	// A player joined: what they've seen, as they last saw it.
	void join(PlayerSAO *sao);
	// After the matter's step: `stepped`, whether it took one (what it happened() is then this step's).
	void step(float dtime, bool stepped);

private:
	Server &m_server;
	float m_show = 0; // s since the particles were last spawned
};
