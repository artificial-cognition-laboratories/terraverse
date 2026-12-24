#include "library/universe/entities/movement/src/ladder.h"

namespace movement {

v3f Ladder::step(const On &on, v3f next)
{
	// at its feet or its chest: a ladder's foot, and its top as it climbs off it
	m_on = on.free && m_opts.climbable && (m_opts.climbable(on.foot + v3d(0, 0.2, 0)) || m_opts.climbable(on.foot + v3d(0, 1.1, 0)));
	if (!m_on)
		return next;
	next.Y = on.ahead > 0.1f || on.jump ? UP : on.hold ? 0 : -DOWN;
	return next;
}

} // namespace movement
