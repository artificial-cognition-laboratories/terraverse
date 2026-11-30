// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flora::mesh {

using Cell = std::array<int32_t, 3>;

/*
	A plant's cells kept by where they are: open addressing on one array, a
	cell packed in a key (21 bits an axis), so a crown at sixteenths (millions
	of them) is no node allocated each and no pointer chased each (std's
	unordered_map was most of a plant mesh's time, sprint 138). Walked in its
	slots' order: what's made from it never hangs on that.
*/
template <class T>
class CellMap
{
public:
	size_t size() const { return m_size; }
	bool empty() const { return m_size == 0; }

	T *find(const Cell &c)
	{
		if (m_keys.empty())
			return nullptr;
		const uint64_t k = key(c);
		for (size_t i = slot(k);; i = (i + 1) & mask()) {
			if (m_keys[i] == k)
				return &m_values[i];
			if (m_keys[i] == EMPTY)
				return nullptr;
		}
	}
	const T *find(const Cell &c) const { return const_cast<CellMap *>(this)->find(c); }
	bool count(const Cell &c) const { return find(c) != nullptr; }
	T &at(const Cell &c)
	{
		if (T *v = find(c))
			return *v;
		throw std::out_of_range("flora: no such cell");
	}
	const T &at(const Cell &c) const { return const_cast<CellMap *>(this)->at(c); }
	// The cell's value, `value` put there first if it has none: and whether it was
	std::pair<T *, bool> try_emplace(const Cell &c, const T &value)
	{
		if ((m_size + 1) * 2 > m_keys.size())
			grow();
		const uint64_t k = key(c);
		for (size_t i = slot(k);; i = (i + 1) & mask()) {
			if (m_keys[i] == k)
				return { &m_values[i], false };
			if (m_keys[i] == EMPTY) {
				m_keys[i] = k;
				m_values[i] = value;
				m_size++;
				return { &m_values[i], true };
			}
		}
	}
	T &operator[](const Cell &c) { return *try_emplace(c, T{}).first; }

	// Each cell and its value, in no order to depend on
	template <class F> void each(F &&f) const
	{
		for (size_t i = 0; i < m_keys.size(); i++)
			if (m_keys[i] != EMPTY)
				f(cellOf(m_keys[i]), m_values[i]);
	}

private:
	static constexpr uint64_t EMPTY = ~0ull;
	static constexpr int32_t BIAS = 1 << 20; // a cell's axis, −2²⁰ to 2²⁰

	static uint64_t key(const Cell &c)
	{
		for (const int32_t v : c)
			if (v < -BIAS || v >= BIAS)
				throw std::out_of_range("flora: a cell too far out to key");
		return (uint64_t)(c[0] + BIAS) | (uint64_t)(c[1] + BIAS) << 21 | (uint64_t)(c[2] + BIAS) << 42;
	}
	static Cell cellOf(uint64_t k)
	{
		const uint64_t m = (1u << 21) - 1;
		return { (int32_t)(k & m) - BIAS, (int32_t)(k >> 21 & m) - BIAS, (int32_t)(k >> 42 & m) - BIAS };
	}
	size_t mask() const { return m_keys.size() - 1; }
	// (the product's top bits: the best mixed)
	size_t slot(uint64_t k) const { return (size_t)((k * 0x9E3779B97F4A7C15ull) >> m_shift); }
	void grow()
	{
		std::vector<uint64_t> keys = std::move(m_keys);
		std::vector<T> values = std::move(m_values);
		m_keys.assign(keys.empty() ? 64 : keys.size() * 2, EMPTY);
		m_shift = 64;
		for (size_t n = m_keys.size(); n > 1; n >>= 1)
			m_shift--;
		m_values.assign(m_keys.size(), T{});
		m_size = 0;
		for (size_t i = 0; i < keys.size(); i++)
			if (keys[i] != EMPTY)
				for (size_t j = slot(keys[i]);; j = (j + 1) & mask())
					if (m_keys[j] == EMPTY) {
						m_keys[j] = keys[i];
						m_values[j] = std::move(values[i]);
						m_size++;
						break;
					}
	}

	std::vector<uint64_t> m_keys;
	std::vector<T> m_values;
	size_t m_size = 0;
	int m_shift = 64;
};

} // namespace flora::mesh
