// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/platform/util/data/spans.h"
#include <algorithm>

u32 Spans::take(u32 n)
{
	m_taken += n;
	for (size_t k = 0; k < m_free.size(); k++) {
		auto &[first, count] = m_free[k];
		if (count < n)
			continue;
		const u32 at = first;
		first += n;
		count -= n;
		if (!count)
			m_free.erase(m_free.begin() + k);
		return at;
	}
	const u32 at = m_end;
	m_end += n;
	return at;
}

u32 Spans::trim()
{
	if (!m_free.empty() && m_free.back().first + m_free.back().second == m_end) {
		m_end = m_free.back().first;
		m_free.pop_back();
	}
	return m_end;
}

void Spans::give(u32 first, u32 n)
{
	m_taken -= n;
	auto it = m_free.insert(std::lower_bound(m_free.begin(), m_free.end(), std::make_pair(first, 0u)), { first, n });
	if (it + 1 != m_free.end() && it->first + it->second == (it + 1)->first) {
		it->second += (it + 1)->second;
		m_free.erase(it + 1);
	}
	if (it != m_free.begin() && (it - 1)->first + (it - 1)->second == it->first) {
		(it - 1)->second += it->second;
		m_free.erase(it);
	}
}
