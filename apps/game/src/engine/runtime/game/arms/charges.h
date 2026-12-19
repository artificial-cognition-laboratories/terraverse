// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace arms {

/*
	The charges placed in a world, and by whom (sprint 154): what a detonator sets off is its holder's
	within its range, found here rather than by scanning the map. Kept in the world's charges.json, so
	what's placed stays placed across a restart. A position's kept until it's set off or found not to be a
	charge any more (dug, blasted): what's here is what was placed, not a promise it's still there.
*/
class Charges
{
public:
	using Placed = std::map<v3s16, std::string>; // who placed each
	struct Opts
	{
		std::string file; // the world's charges.json, written as they change
		Placed placed;    // what was kept there (read)
	};
	explicit Charges(Opts o) : o(std::move(o)) {}
	// Those kept in `file`: none if there's no file yet; throws on one that isn't what was written.
	static Placed read(const std::string &file);

	// `who` placed a charge at p.
	void placed(v3s16 p, const std::string &who);
	// What was at p is gone, or set off.
	void forget(v3s16 p);
	// `who`'s within `range` nodes of `near`, nearest first.
	std::vector<v3s16> of(const std::string &who, v3f near, float range) const;

private:
	void save() const;

	Opts o;
};

} // namespace arms
