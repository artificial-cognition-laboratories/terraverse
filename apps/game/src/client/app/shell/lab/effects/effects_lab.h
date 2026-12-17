// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/lab.h"
#include "src/client/app/shell/lab/effects/stage.h"
#include "src/client/app/shell/host/shell.h"
#include "library/render/effects/effects.h"
#include <chrono>
#include <string>
#include <vector>

namespace lab {

/*
	The effects lab (planning/sprint-183-effects.md): effects made by eye. The file's effects (the library's
	lab/effects.json, the reference set), one open at a time: its definition edited as JSON on the page, played
	on the stage as it changes, again and again, still or moving (a trail's), once or many times over (the cost at
	the budget). Save writes the file. The page sends the moves (effects.*, bridge/effects.ts); this answers them,
	and tells it how many voxels there are and what they cost, a few times a second.
*/
class EffectsLab : public Lab
{
public:
	struct Opts
	{
		shell::Shell &shell;
		std::string file; // the effects file, in the checkout
	};

	// Throws an err::Error for a file it can't read
	explicit EffectsLab(Opts opts);
	void draw(const Frame &frame) override;
	bool mouse(const SEvent &event) override;

	// How the open effect is played
	enum class Motion { Still, Circle, Throw };

private:
	void verbs();
	Json::Value state() const;
	// The open effect played again from the start, as many as asked, where they're put
	void replay();
	void steer();
	struct Placed
	{
		v3f at, dir;
	};
	Placed placed(uint32_t copy) const;
	void report(float dt, double step_ms, double draw_ms);
	size_t open() const;

	Opts m_opts;
	std::vector<effects::EffectDef> m_defs;
	std::vector<effects::Def> m_baked; // each of m_defs, made ready
	std::string m_open;                // the effect being worked on
	bool m_changed = false;            // since the file was read or saved
	effects::Effects m_fx;
	std::vector<effects::Id> m_playing;
	effects_lab::Stage m_stage;
	effects_lab::Scene m_scene = effects_lab::Scene::Night;
	Motion m_motion = Motion::Still;
	bool m_repeat = true;
	uint32_t m_copies = 1;
	v3f m_at{ 0, 1, 0 };   // where it plays (a click on the floor moves it)
	float m_clock = 0;     // s since it was last played
	uint64_t m_seed = 1;
	float m_since = 0;     // s since the page was last told
	double m_step_ms = 0, m_draw_ms = 0;
	uint32_t m_frames = 0;
	shell::Intents m_intents; // last: what it answers goes first
};

} // namespace lab
