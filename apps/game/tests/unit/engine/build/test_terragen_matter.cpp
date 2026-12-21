// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// terragen's one test that reads the game's data (assets/matter), so it runs
// in the engine. The rest of terragen's tests are tests/library/terragen.
#include "tests/unit/unit.h"

#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "library/universe/matter/matter/matter.h"
#include "src/engine/platform/system/porting.h"
#include <cmath>
#include <string>

using namespace terragen;


// terragen weathers rock by its own copy of the matter data (it reads no
// files): the copy must be the data
TEST_CASE("TerragenMatter: terragen's copy of the rock data is the matter data")
{
	const matter::Matter m = matter::Matter::load(porting::path_share + DIR_DELIM "matter");
	for (int r = 0; r < (int)Rock::Count; r++) {
		if ((Rock)r == Rock::Ice)
			continue;
		const ParentRock &p = parentRock((Rock)r);
		const matter::RockKind &kind = m.rock(ROCK_NAMES[r]);
		size_t named = 0;
		for (const ParentMineral &pm : p.minerals) {
			if (!pm.id)
				continue;
			named++;
			const size_t index = m.index(pm.id);
			double share = -1;
			for (const matter::RockKind::Part &part : kind.minerals)
				if (part.substance == index)
					share = part.share;
			CHECK_MESSAGE(std::fabs(share - pm.share / 65536.0) < 0.002, ROCK_NAMES[r] << ": " << pm.id << " is " << share << " of it in the data");
			const matter::Substance &sub = m.substances()[index];
			const double rate = sub.weathers ? sub.weathers->rate : 0, keep = sub.weathers ? sub.weathers->keep : 0;
			CHECK_MESSAGE((std::fabs(rate - pm.rate / 65536.0) < 0.002 && std::fabs(keep - pm.keep / 65536.0) < 0.002),
					pm.id << " weathers at " << rate << " keeping " << keep << " in the data");
			const int finest = sub.grain ? (int)matter::bandOf(*sub.grain) : -1;
			CHECK_MESSAGE(finest == pm.finest, pm.id << " comes apart at band " << finest << " in the data");
		}
		CHECK_MESSAGE(named == kind.minerals.size(), ROCK_NAMES[r] << ": " << kind.minerals.size() << " minerals in the data");
		CHECK_MESSAGE((int)matter::bandOf(kind.grain) == p.crystals, ROCK_NAMES[r] << ": its crystals' band");
		CHECK_MESSAGE(std::fabs(kind.crumbles - p.crumbles / 65536.0) < 0.002, ROCK_NAMES[r] << " crumbles at " << kind.crumbles << " in the data");
	}
}
