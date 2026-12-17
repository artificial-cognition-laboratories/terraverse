// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include <json/json.h>
#include <cstdint>

namespace lab::floragen {

/*
	One plant as the floragen lab shows it (planning/sprint-173-floragen-lab.md):
	its whole lineage, where it stands (its site, and the ground's shape), how old
	and when, and which individual.
	Everything flora::traits and flora::grown read, so a favourite regrows
	exactly whatever a world's lineages later become.
*/
// The ground it stands on: a shape (an index of ground::shapes()) and how steep, 0..1
struct Lay
{
	int shape = 0;
	double steep = 0.5;
};

struct Specimen
{
	flora::Lineage lineage;
	flora::Site site;
	flora::Life life;
	uint32_t individual = 1;
	Lay ground;
};

// It written out and read back (the seam: candidates.json, and the page), and what tells two apart.
namespace specimen {

Json::Value json(const Specimen &s);
// Throws std::runtime_error naming the field for anything that isn't one.
Specimen read(const Json::Value &json);
Json::Value siteJson(const flora::Site &site);
flora::Site site(const Json::Value &json);
uint64_t hash(const Specimen &s);
// What its site makes of it.
flora::Traits traits(const Specimen &s);

} // namespace specimen

} // namespace lab::floragen
