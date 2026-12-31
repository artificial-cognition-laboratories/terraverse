// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>

namespace headless {

/*
	What a body senses, what it can be asked to do, and what its skills may know (sprint 209): fixed as it's placed, and
	all its manifest says. terra resolves an experiment's presets into one (apps/cli, terra/body/fit) and hands it over
	as JSON, `--fit`. What's left out of the JSON is a whole body's: every sense and skill, no eye.

	  { "eye": { "width": 320, "height": 240, "rate": 30 } | null,
	    "senses": { "imu": { "rate": 20, "noise": 0.02 }, … },      the senses it has: no others
	    "muscles": true,                                            /legs, /look, /hands (/say is anyone's)
	    "skills": ["goTo", …], "knows": "seen" | "loaded", "truth": false,
	    "reflexes": ["air", …],                                     those it may turn on: every one starts off
	    "memory": true }                                            whether its body remembers places for it

	What a sense isn't in, isn't worked out; and what's withheld is never mentioned to the mind.
*/
struct Fit
{
	struct Eye
	{
		unsigned width = 320, height = 240;
		float rate = 30; // pictures a second
	};
	struct Sense
	{
		std::optional<float> rate; // readings a second; none: its own
		float noise = 0;           // one standard deviation, in its components' unit
	};
	enum class Knows { Seen, Loaded }; // what its eyes have met, or all the client's been sent

	std::optional<Eye> eye;
	std::optional<std::map<std::string, Sense>> senses; // by name; none: every one
	bool muscles = true;
	std::optional<std::set<std::string>> skills; // none: every one
	Knows knows = Knows::Loaded;
	std::optional<std::set<std::string>> reflexes; // those its mind may turn on; none: every one
	bool memory = true;
	bool truth = false; // where it really is, and what its legs did: for the record, never the mind

	// Throws BaseException naming what isn't a fit's. Whether a name is a sense or a skill is Senses' and Skills' to say.
	static Fit read(const std::string &json);
};

} // namespace headless
