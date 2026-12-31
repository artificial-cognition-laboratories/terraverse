// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/fit.h"
#include "src/client/app/headless/senses/sense.h"
#include <random>
#include <string>
#include <vector>

namespace headless {

/*
	What a body senses (axon.body/1's senses), those its fit asks for, read from its player after each step. SI and the
	contract's frames: the place `world` is local (x east, y north, z up, a node a metre); the body's base and head are
	flu (x forward, y left, z up).

	  /imu          head    the specific force and turn an IMU in the head would read
	  /contact      base    on the ground, climbing, in a liquid
	  /interoception        health and breath, as fractions; dead
	  /position     world   where it is and which way it looks: exact, so no raw fit has it
	  /blocks       world   the blocks round it, named: the labelled tier
	  /chat                 a line someone said, and who
	  /joints               every joint of the figure, as it's posed (rig.h); /joint_speeds, how fast each turns
	  /touch        base    which parts of it something's against
	  /pain         base    a hurt, as it comes: how hard, from where, to what part; /hurt, the same in words
	  /sounds               what it hears, named, and which way (/hearing, the sound itself, is Ears')
	  /held                 what's in its hand; /slots, every slot; /things, what it's gained and lost
	  /around               threats, night and weather, as they change

	Each is a leaf (senses/); this owns when it's due, its noise, and its stamp.
*/
class Senses
{
public:
	struct Opts
	{
		const Fit &fit;
	};
	// Throws BaseException for a sense that isn't one, or noise on one that isn't numbers.
	explicit Senses(Opts o);

	// The senses it has, as the manifest declares them.
	Json::Value declared() const;
	// Whether it has one, by its name; and whether any it has goes by what's about (Aware).
	bool has(const std::string &name) const;
	// Readings due at `now` (ms, the body's clock), the player having just moved: `moment`. Each { ch, at, v } or { ch, at, text }.
	std::vector<Json::Value> read(unsigned long long now, const Moment &moment);

private:
	struct Has
	{
		std::string channel;
		Json::Value declared;
		std::unique_ptr<Sense> sense;
		unsigned long long every; // ms; 0: whenever there's something
		float noise = 0;
		unsigned long long next = 0;
	};

	std::vector<Has> m_has;
	std::mt19937 m_dice{ std::random_device{}() }; // noise: an instrument's, never the same twice
};

} // namespace headless
