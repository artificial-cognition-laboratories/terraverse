// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/preview.h"
#include "library/universe/entities/figure/src/catalogue.h"
#include <cmath>

namespace figure {

namespace {
constexpr float AGAIN = 0.6f; // s stood between one play of a move and the next
// nodes a recorded leg is, as Strides makes it ours
constexpr float LEG = (THIGH + SHIN) * FIGURE_SCALE;
} // namespace

void Preview::show(const std::string &role)
{
	const std::shared_ptr<const Catalogue> c = m_library.current();
	m_role = role;
	m_cycle = c->cycles().count(role) > 0;
	m_wait = 0;
	m_posing.emplace(m_library);
	// a stride alone, not the game's mix of them at its pace: what's picked is what's seen
	m_posing->pin(m_cycle ? std::optional(role) : std::nullopt);
}

Bones Preview::step(float dt)
{
	const std::shared_ptr<const Catalogue> c = m_library.current();
	const bool crouched = m_role.rfind("crouch", 0) == 0;
	v3f going(0);
	if (m_cycle && c->cycles().count(m_role)) {
		const Cycle &cycle = c->cycle(m_role);
		const float pace = (m_pace >= 0 ? m_pace : cycle.pace) * LEG;
		const float way = cycle.way * core::DEGTORAD;
		going = v3f(std::sin(way), 0, std::cos(way)) * pace;
	} else if (c->clips().count(m_role) && !m_posing->moves().role()) {
		m_wait -= dt;
		if (m_wait <= 0) {
			m_posing->play(m_role);
			m_wait = AGAIN;
		}
	}
	return m_posing->pose(dt, going, 0, false, crouched ? Stance::CROUCH : Stance::STAND, 0, std::nullopt, 0, Contacts{},
			[](v3f) { return 0.f; }, [](v3f, float) { return v3f(0); });
}

} // namespace figure
