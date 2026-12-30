// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/platform/threading/turns.h"
#include <chrono>
#include <utility>

void Turns::hold()
{
	std::lock_guard lock(m_mutex);
	m_held = true;
}

std::optional<u32> Turns::step(float dt, u32 patience_ms)
{
	std::unique_lock lock(m_mutex);
	if (!m_held)
		return std::nullopt;
	m_asked = dt;
	const u32 mine = ++m_count;
	if (!m_stepped.wait_for(lock, std::chrono::milliseconds(patience_ms), [&] { return m_done >= mine; }))
		return std::nullopt;
	return mine;
}

void Turns::release()
{
	std::lock_guard lock(m_mutex);
	m_held = false;
	m_asked.reset();
}

bool Turns::held()
{
	std::lock_guard lock(m_mutex);
	return m_held;
}

std::optional<float> Turns::next()
{
	std::lock_guard lock(m_mutex);
	return std::exchange(m_asked, std::nullopt);
}

void Turns::done()
{
	{
		std::lock_guard lock(m_mutex);
		m_done = m_count;
	}
	m_stepped.notify_all();
}

u32 Turns::count()
{
	std::lock_guard lock(m_mutex);
	return m_count;
}
