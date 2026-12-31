// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include <json/json.h>
#include <cstdint>
#include <string>

namespace creatures {

/*
	One creature as text (sprints 175, 177): its plan, genes and coat, the
	preset it was started from, and which individual. All fauna::rig reads,
	so it's made again exactly. The seam every path of a creature crosses:
	the faunagen lab's favourites, a mod's species (content.creatures), and
	a creature in the world, sent to each client to draw.
*/
struct Specimen
{
	std::string preset; // the preset it came from, by name
	fauna::Creature creature;
	uint32_t individual = 0;
	// Its species' temper (temper.h's id), for one in the world: whoever sees it can tell a wolf from a deer. "": not said.
	std::string temper;
};

// It written out and read back (the seam: candidates.json, and the page), and what tells two apart.
namespace specimen {

// { plan, preset, genes: { id: value }, coat: { back: "#rrggbb", … }, individual }
Json::Value json(const Specimen &s);
// Throws std::runtime_error naming the field for anything that isn't one.
Specimen read(const Json::Value &json);
uint64_t hash(const Specimen &s);
// As one line of text (a creature's object property, sent to each client), and read back: throws std::runtime_error.
std::string line(const Specimen &s);
Specimen fromLine(const std::string &text);
// The creature its individual is.
fauna::Creature creature(const Specimen &s);

// A coat's colours by name, in order: what the page and the file call them.
struct CoatPart
{
	const char *id;
	uint32_t fauna::Coat::*colour;
};
extern const CoatPart COAT_PARTS[5];
std::string hex(uint32_t rgb);
// Throws std::runtime_error for what isn't "#rrggbb".
uint32_t rgb(const std::string &hex);

} // namespace specimen

} // namespace creatures
