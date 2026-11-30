// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/frame/budget.h"
#include "library/trace/trace.h"
#include "src/shared/platform/system/porting.h"
#include <algorithm>
#include <limits>

namespace frame {

// how fast the pool follows the frames: down hard when one ran over, back up a little each with room
constexpr double SHRINK = 0.6;
constexpr u64 GROW_US = 250;

Budget::Budget(Opts o) : o(o), m_pool_us(o.most_us) {}

void Budget::begin()
{
	if (m_begun)
		m_pool_us = m_worked_us > o.frame_us ? std::max<u64>(o.least_us, m_pool_us * SHRINK)
				: std::min(o.most_us, m_pool_us + GROW_US);
	m_begun = true;
	m_frame_start = porting::getTimeUs();
	m_spent_us = 0;
}

void Budget::end()
{
	if (!m_begun)
		return; // (the first frame's wait)
	m_worked_us = porting::getTimeUs() - m_frame_start;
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
