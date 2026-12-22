// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

/*
	The world's sounds as data (sprint 163): every recorded grain, read from the sound store (assets/sound,
	written by bun sweep:sound) at start. A sound is an event (a step, a chop) on a surface, and a surface is
	never named by a block: each set in the store says what it's the sound of (how the matter's held, its grain,
	its density), and a block's matter finds the nearest. A new surface is a new set, never code.
*/
namespace sound {

// How matter is held where it's struck: what it is decides the rest, but not this (logs and leaves are both wood).
enum class Hold { SOLID, LOOSE, TURF, FOLIAGE, PLANT, LIQUID };

// What a place is made of, as far as sound cares. A fact not known is left empty.
struct Matter
{
	Hold hold;
	std::optional<float> grain;    // mm: its grains' size (loose ground: 20 gravel, 0.3 sand, 0.01 silt)
	std::optional<float> density;  // kg/m³: the substance's own, not the heap's
	std::optional<float> hardness; // Mohs
};

// One recorded sound.
struct Grain
{
	std::string file; // the store's own path: step/gravel/3.ogg
	float seconds;
	float peak;       // dBFS, after the pipeline's levelling
};

// An event's sound on one kind of surface: its grains, each a take of the same thing.
struct Set
{
	std::string event; // step, land, dig, chop, fall, call
	std::string name;  // gravel: for people, never matched on; a call's, the creature's (crow)
	std::optional<Matter> matter; // what it's struck on; none for what isn't (a creature's call), found by name
	float force;       // how hard its grains were struck: 1 an ordinary walk, 0.3 a careful step, 3 a run
	std::vector<Grain> grains;
	float gain = 0;    // dB, as tuned by ear in the sound lab: how much louder or softer than the pipeline levelled it
	float pitch = 1;   // playback rate, as tuned by ear: 1 as recorded
};

// The store isn't there, or isn't what it should be: which file, and what's wrong with it.
struct SoundError : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

class Catalogue
{
public:
	// The store in `dir` (its sound.json, and every grain it names there). Throws SoundError.
	static Catalogue open(const std::string &dir);
	// A store's sound.json alone; `where` names it in errors. Throws SoundError.
	static Catalogue parse(const std::string &text, const std::string &where);

	// The set for `event` nearest to `matter`, held the same way, and of those sets of one matter, the one
	// recorded nearest `force` (a store's soft, ordinary and hard takes of one surface); none if it has none.
	const Set *find(std::string_view event, const Matter &matter, float force = 1) const;
	// The set `event`/`name` (a creature's calls: call/crow); none if the store has none.
	const Set *named(std::string_view event, std::string_view name) const;
	const std::vector<Set> &sets() const { return m_sets; }
	// A set's gain (dB) and pitch, as tuned by ear (the sound lab). Throws SoundError for no set `event`/`name`.
	void tune(std::string_view event, std::string_view name, float gain, float pitch);

private:
	explicit Catalogue(std::vector<Set> sets) : m_sets(std::move(sets)) {}
	std::vector<Set> m_sets;
};

// The hold's name in the store ("solid", "loose", ...), and back; an unknown name, none.
std::string_view name(Hold hold);
std::optional<Hold> hold(std::string_view name);

} // namespace sound
