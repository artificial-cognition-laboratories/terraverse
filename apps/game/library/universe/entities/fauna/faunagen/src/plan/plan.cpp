// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/fauna/faunagen/src/plan/plan.h"
#include "library/universe/entities/fauna/faunagen/src/genes/biped.h"
#include "library/universe/entities/fauna/faunagen/src/genes/bird.h"
#include "library/universe/entities/fauna/faunagen/src/genes/quadruped.h"
#include <stdexcept>

namespace fauna {

const std::vector<PlanRow> &plans()
{
	static const std::vector<PlanRow> rows = {
		{ Plan::Quadruped, "quadruped", quadrupedGenes(), quadrupedPresets(), quadruped },
		{ Plan::Bird, "bird", birdGenes(), birdPresets(), bird },
		{ Plan::Biped, "biped", bipedGenes(), bipedPresets(), biped },
	};
	return rows;
}

const PlanRow &row(Plan plan)
{
	for (const PlanRow &r : plans())
		if (r.plan == plan)
			return r;
	throw std::invalid_argument("fauna: no such plan");
}

Rig rig(const Creature &c)
{
	const PlanRow &r = row(c.plan);
	if (c.genes.size() != r.genes.size())
		throw std::invalid_argument(std::string("fauna: a ") + r.id + " has " + std::to_string(r.genes.size()) +
				" genes, not " + std::to_string(c.genes.size()));
	for (size_t i = 0; i < c.genes.size(); i++) {
		const GeneSpec &g = r.genes[i];
		// as the lab writes them back, decimals a hair outside are still the edge
		const float slack = (g.hi - g.lo) * 1e-4f;
		if (!(c.genes[i] >= g.lo - slack && c.genes[i] <= g.hi + slack))
			throw std::invalid_argument(std::string("fauna: ") + g.id + " is " + std::to_string(c.genes[i]) +
					", outside " + std::to_string(g.lo) + " .. " + std::to_string(g.hi));
	}
	return r.rig(c);
}

const Preset *preset(const std::string &name)
{
	for (const PlanRow &r : plans())
		for (const Preset &p : r.presets)
			if (name == p.name)
				return &p;
	return nullptr;
}

size_t gene(Plan plan, const std::string &id)
{
	const PlanRow &r = row(plan);
	for (size_t i = 0; i < r.genes.size(); i++)
		if (id == r.genes[i].id)
			return i;
	throw std::invalid_argument("fauna: a " + std::string(r.id) + " has no gene " + id);
}

} // namespace fauna
