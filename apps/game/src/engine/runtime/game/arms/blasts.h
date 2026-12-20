// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/game/people.h"
#include "library/platform/base/irr_v3d.h"
#include <deque>

namespace engine { struct World; }

namespace arms {

class Charges;
class Effects;
struct Table;

/*
	Blasts (sprint 154): energy released at a point. Its pressure front (engine/runtime/game/arms/blast) cuts the
	ground, flings and breaks machines and throws rubble (the workshop's Motion::blast, which lays what it
	digs round it as a rim); here, what that doesn't: players hurt by its overpressure and pushed by its
	impulse, unless solid ground stands between; charges it reaches set off in turn; a share of it as heat
	in the matter where it went off; and its flash and smoke.
*/
class Blasts
{
public:
	struct Opts
	{
		engine::World &world;
		const Table &table;
		Charges &charges;
		Effects &effects;
	};
	explicit Blasts(Opts o) : o(o) {}

	// `joules` released at `at` (nodes), and every charge it sets off after it.
	void release(v3f at, double joules);

private:
	struct Pending
	{
		v3f at;
		double joules;
	};
	// One blast, adding the charges it sets off to `next`.
	void one(const Pending &b, std::deque<Pending> &next);
	// How packed in it is: 1 in the open, up to TAMPED with solid blocks all round it.
	float packed(v3f at) const;
	// Players near it: hurt and pushed.
	void players(v3f at, double kg);
	// Charges near it it sets off: taken out of the map, to go off in turn.
	void charges(v3f at, double kg, std::deque<Pending> &next);

	Opts o;
};

} // namespace arms
