#include "library/universe/entities/navigate/src/memory.h"

#include <algorithm>
#include <map>

namespace navigate {

namespace {

float away(v3s16 chunk, const v3f &from); // to its nearest corner or face, nodes

} // namespace

const Cell &Memory::at(v3s16 p) const
{
	static const Cell UNKNOWN;
	const auto it = m_chunks.find(chunkOf(p));
	return it == m_chunks.end() ? UNKNOWN : it->second->cells[indexIn(p)];
}

void Memory::set(v3s16 p, const Cell &cell)
{
	if (at(p) == cell)
		return;
	own(chunkOf(p)).cells[indexIn(p)] = cell;
}

void Memory::set(v3s16 chunk, const std::shared_ptr<const Chunk> &cells)
{
	m_chunks[chunk] = std::make_shared<Chunk>(*cells);
}

Window Memory::window(v3s16 round) const
{
	const v3s16 middle = chunkOf(round), least = middle - v3s16(Window::REACH, Window::REACH, Window::REACH);
	std::vector<std::shared_ptr<const Chunk>> held(Window::SIDE * Window::SIDE * Window::SIDE);
	for (int z = 0; z < Window::SIDE; z++)
		for (int y = 0; y < Window::SIDE; y++)
			for (int x = 0; x < Window::SIDE; x++)
				if (const auto it = m_chunks.find(least + v3s16(x, y, z)); it != m_chunks.end())
					held[(z * Window::SIDE + y) * Window::SIDE + x] = it->second;
	return Window(middle, std::move(held));
}

void Memory::forget(v3s16 from)
{
	if (m_chunks.size() <= m_opts.chunks)
		return;
	std::vector<std::pair<float, v3s16>> by;
	by.reserve(m_chunks.size());
	for (const auto &[at, chunk] : m_chunks)
		by.emplace_back(away(at, v3f::from(from)), at);
	std::sort(by.begin(), by.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	// an eighth more than it must, so it isn't done again at once
	for (size_t i = m_opts.chunks * 7 / 8; i < by.size(); i++)
		m_chunks.erase(by[i].second);
}

std::vector<Memory::Found> Memory::find(v3f from, float within, size_t count, const std::function<bool(u16)> &wanted) const
{
	if (count == 0)
		return {};
	std::vector<std::pair<float, v3s16>> near;
	for (const auto &[at, chunk] : m_chunks)
		if (const float d = away(at, from); d <= within)
			near.emplace_back(d, at);
	std::sort(near.begin(), near.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	std::unordered_map<u16, bool> asked; // `wanted` once a kind
	std::vector<Found> out;
	const auto nearer = [](const Found &a, const Found &b) { return a.away < b.away; };
	for (const auto &[d, at] : near) {
		if (out.size() == count && d > out.front().away)
			break; // (a heap: its front's the furthest kept)
		const Chunk &chunk = *m_chunks.at(at);
		for (int i = 0; i < (int)chunk.cells.size(); i++) {
			const Cell &c = chunk.cells[i];
			if (!c.known())
				continue;
			auto known = asked.find(c.what);
			if (known == asked.end())
				known = asked.emplace(c.what, wanted(c.what)).first;
			if (!known->second)
				continue;
			const v3s16 p = at * SPAN + v3s16(i % SPAN, i / SPAN % SPAN, i / (SPAN * SPAN));
			const float far = (v3f::from(p) - from).getLength();
			if (far > within || (out.size() == count && far >= out.front().away))
				continue;
			if (out.size() == count) {
				std::pop_heap(out.begin(), out.end(), nearer);
				out.pop_back();
			}
			out.push_back({ p, c.what, far });
			std::push_heap(out.begin(), out.end(), nearer);
		}
	}
	std::sort(out.begin(), out.end(), nearer);
	return out;
}

std::vector<Memory::Kind> Memory::kinds(v3f from, float within) const
{
	std::map<u16, Kind> by;
	for (const auto &[at, chunk] : m_chunks) {
		if (away(at, from) > within)
			continue;
		for (int i = 0; i < (int)chunk->cells.size(); i++) {
			const Cell &c = chunk->cells[i];
			if (!c.known())
				continue;
			const v3s16 p = at * SPAN + v3s16(i % SPAN, i / SPAN % SPAN, i / (SPAN * SPAN));
			const float far = (v3f::from(p) - from).getLength();
			if (far > within)
				continue;
			Kind &k = by.try_emplace(c.what, Kind{ c.what, 0, { p, c.what, far } }).first->second;
			k.count++;
			if (far < k.nearest.away)
				k.nearest = { p, c.what, far };
		}
	}
	std::vector<Kind> out;
	for (const auto &[what, kind] : by)
		out.push_back(kind);
	return out;
}

Chunk &Memory::own(v3s16 chunk)
{
	std::shared_ptr<Chunk> &held = m_chunks[chunk];
	if (!held)
		held = std::make_shared<Chunk>();
	else if (held.use_count() > 1)
		held = std::make_shared<Chunk>(*held);
	return *held;
}

namespace {

float away(v3s16 chunk, const v3f &from)
{
	const v3f least = v3f::from(chunk * SPAN) - v3f(0.5f), most = least + v3f(SPAN);
	const auto off = [](float v, float a, float b) { return v < a ? a - v : v > b ? v - b : 0; };
	return v3f(off(from.X, least.X, most.X), off(from.Y, least.Y, most.Y), off(from.Z, least.Z, most.Z)).getLength();
}

} // namespace

} // namespace navigate
