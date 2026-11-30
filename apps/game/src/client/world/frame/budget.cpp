// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/frame/budget.h"
#include "library/trace/trace.h"
#include "src/shared/platform/system/porting.h"
#include <algorithm>
#include <limits>

namespace frame {

// how fast what the rest of a frame takes is learnt down (up, it's taken at once: a heavy frame mustn't be overfilled)
constexpr double EASE = 0.1;

Budget::Budget(Opts o) : o(o), m_pool_us(o.most_us) {}

void Budget::begin()
{
	if (m_begun) {
		const double room = (double)o.frame_us - o.margin_us - m_rest_us;
		m_pool_us = (u64)std::clamp(room, (double)o.least_us, (double)o.most_us);
	}
	m_begun = true;
	m_frame_start = porting::getTimeUs();
	m_spent_us = 0;
}

void Budget::end()
{
	if (!m_begun)
		return; // (the first frame's wait)
	m_worked_us = porting::getTimeUs() - m_frame_start;
	const double rest = m_worked_us > m_spent_us ? (double)(m_worked_us - m_spent_us) : 0;
	m_rest_us = rest > m_rest_us ? rest : m_rest_us + (rest - m_rest_us) * EASE;
	trace::count("Frame budget: pool [us]", m_pool_us, trace::Fold::Last);
	trace::count("Frame budget: spent [us]", m_spent_us, trace::Fold::Last);
}

Slice Budget::slice(const std::string &who, u64 most_us)
{
	if (!m_begun)
		return Slice(*this, who, std::numeric_limits<u64>::max());
	return Slice(*this, who, std::min(left(), most_us));
}

Slice Budget::slice(const std::string &who, u64 most_us, u64 least_us)
{
	if (!m_begun)
		return Slice(*this, who, std::numeric_limits<u64>::max());
	return Slice(*this, who, std::max(least_us, std::min(left(), most_us)));
}

bool Budget::room(u64 usual_us) const
{
	return !m_begun || m_spent_us == 0 || usual_us <= left();
}

void Budget::charge(const std::string &who, u64 us)
{
	m_spent_us += us;
	trace::count("Frame budget: " + who + " [us]", us, trace::Fold::Sum);
}

u64 Budget::left() const
{
	return m_pool_us > m_spent_us ? m_pool_us - m_spent_us : 0;
}

void Budget::spent(const std::string &who, u64 us, u32 units)
{
	charge(who, us);
	trace::count("Frame budget: " + who + " done [#]", units, trace::Fold::Sum);
}

Slice::Slice(Budget &budget, const std::string &who, u64 allowed_us) :
	m_budget(budget), m_who(who), m_start(porting::getTimeUs()), m_allowed(allowed_us), m_last(m_start)
{}

Slice::~Slice()
{
	m_budget.spent(m_who, porting::getTimeUs() - m_start, m_units);
}

bool Slice::more()
{
	const u64 now = porting::getTimeUs();
	double &usual = m_budget.usual(m_who);
	if (m_units > 0) {
		// (what the last took, learnt)
		constexpr double LEARN = 0.2;
		const double took = now - m_last;
		usual = usual == 0 ? took : usual + (took - usual) * LEARN;
		if (now - m_start + usual > m_allowed)
			return false;
	}
	m_units++;
	m_last = now;
	return true;
}

void Slice::left(u32 waiting)
{
	trace::count("Frame budget: " + m_who + " waiting [#]", waiting, trace::Fold::Last);
}

} // namespace frame
