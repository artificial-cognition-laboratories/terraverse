// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// Held, letting its tiles go: over the memory budget, unwanted, put away, or lost by the driver (held.cpp takes and
// paints them; split at 400 lines).

#include "src/client/views/game/far/tiles/held.h"
#include "src/engine/platform/system/log.h"
#include "library/platform/trace/trace.h"
#include <IVideoDriver.h>
#include <algorithm>

namespace far {

// What the held tiles' meshes may take, all of them: past it the least
// recently wanted go. (Dropped after ten seconds unwanted, a spot panned away
// from and back to was built again, coarse meanwhile; sprint 114). At 256 MB the
// Planetarium's whole planet from orbit was over it alone: zoomed in, every
// one went, and zooming out built the planet again (bun perf:planetarium)
static constexpr size_t KEEP_BYTES = (size_t)512 << 20;
static constexpr u32 KEEP_UPDATES = 120; // a tile wanted this lately isn't evicted (about two seconds)
static constexpr size_t LET_GO_EACH_FRAME = 8;

void Held::letGo()
{
	if (m_letting_go.empty())
		return;
	TF_ZONE("Far view: old tiles let go");
	const size_t n = std::min(m_letting_go.size(), LET_GO_EACH_FRAME);
	m_letting_go.erase(m_letting_go.end() - n, m_letting_go.end());
}

void Held::drop(std::unordered_map<Key, Entry, Key::Hash>::iterator &it)
{
	if (it->second.built) {
		m_gone.built++;
		m_gone.unseen += !it->second.shown;
		m_gone.unseen_at[std::min<size_t>((size_t)it->first.level, 15)] += !it->second.shown;
	}
	if (it->second.ready)
		counted(it->first, -1);
	m_bytes -= it->second.bytes;
	m_ram -= it->second.ram;
	it = m_tiles.erase(it);
}

bool Held::trim()
{
	size_t gone = 0;
	for (auto it = m_tiles.begin(); it != m_tiles.end();) {
		if (it->second.used == m_frame || m_tiling.top(it->first.face) - it->first.level < KEEP_COARSE) {
			++it;
			continue;
		}
		drop(it);
		gone++;
	}
	m_stats.evicted(gone);
	// (a view put away isn't updated again till it's wanted: what it holds now, said now)
	report();
	infostream << "far: " << m_owner << " trimmed: " << gone << " tiles let go of, " << m_tiles.size() << " kept" << std::endl;
	return gone > 0;
}

void Held::release(Entry &e)
{
	if (!m_driver)
		return; // nothing's on the card till it's drawn: kept
	// each buffer the driver holds (a small one it draws from RAM: kept)
	const auto let = [](TileBuffer &b) {
		if (b.Vertices->Link)
			b.Vertices->release();
		if (b.Indices->Link)
			b.Indices->release();
	};
	for (const auto &part : e.parts)
		let(*part);
	for (const auto &q : e.quarters)
		for (const auto &part : q)
			let(*part);
	std::vector<std::vector<video::SColor>>().swap(e.own); // (only a repaint reads them)
	// what's left in RAM: the buffers the driver didn't take
	size_t kept = 0;
	for (const auto &part : e.parts)
		kept += part->Vertices->Data.size() * sizeof(PackedVertex) + part->Indices->Data.size() * sizeof(u16);
	for (const auto &q : e.quarters)
		for (const auto &part : q)
			kept += part->Indices->Data.size() * sizeof(u16);
	m_ram -= e.ram;
	e.ram = kept;
	m_ram += e.ram;
}

// Every held tile's buffers on the card used, so the driver never lets one go
// as unused (it would upload a released one again, from nothing): touched every
// few seconds of the clock. A tile the driver let go of anyway (its owner didn't
// update it for long) is dropped, to be built again.
bool Held::touch()
{
	if (!m_driver)
		return false;
	// the driver lets a buffer go after 25 s unused (CNullDriver::expireHardwareBuffers):
	// touched every 5. By the clock, not by updates: the sky updates a body's tiles
	// only while it's drawn, so one out of sight went untouched past the driver's limit
	const auto now = std::chrono::steady_clock::now();
	if (now - m_touched < std::chrono::seconds(5))
		return false;
	m_touched = now;
	TF_ZONE("Far view: touch");
	// a tile whose buffer the driver let go anyway is let go of too, and built again
	// (from the disk cache): drawn, it would be uploaded from nothing
	size_t lost = 0;
	for (auto it = m_tiles.begin(); it != m_tiles.end();) {
		Entry &e = it->second;
		bool gone = false;
		const auto use = [&](TileBuffer &b) {
			if (b.Vertices->released()) {
				if (b.Vertices->Link)
					m_driver->updateHardwareBuffer(b.Vertices); // (unchanged: only marks it used)
				else
					gone = true;
			}
			if (b.Indices->released()) {
				if (b.Indices->Link)
					m_driver->updateHardwareBuffer(b.Indices);
				else
					gone = true;
			}
		};
		for (const auto &part : e.parts)
			use(*part);
		for (const auto &q : e.quarters)
			for (const auto &part : q)
				use(*part);
		if (!gone) {
			++it;
			continue;
		}
		drop(it);
		lost++;
	}
	// (the sky's bodies: one out of sight for long is let go of so, and read from the disk cache when seen again)
	if (lost)
		infostream << "far: " << m_owner << ": " << lost << " tiles unseen long enough for the driver to let them go, built again when wanted" << std::endl;
	return lost > 0;
}

bool Held::evict()
{
	if (m_bytes <= KEEP_BYTES)
		return false;
	// the least recently wanted first, down to the budget; nothing wanted
	// lately (the roots are wanted every update: kept). Not just this update's:
	// a tile drawn whole for an update doesn't want its children, and over the
	// budget they went, so the next it split again and found them gone: its
	// oldest kept ancestor stood in, a kilometre-wide tile flashing at the horizon.
	size_t gone = 0;
	std::vector<std::pair<u32, Key>> old;
	for (const auto &[key, e] : m_tiles)
		if (e.used + KEEP_UPDATES < m_frame && m_tiling.top(key.face) - key.level >= KEEP_COARSE)
			old.emplace_back(e.used, key);
	std::sort(old.begin(), old.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (const auto &[used, key] : old) {
		if (m_bytes <= KEEP_BYTES)
			break;
		auto it = m_tiles.find(key);
		drop(it);
		gone++;
	}
	m_stats.evicted(gone);
	return gone > 0;
}

} // namespace far
