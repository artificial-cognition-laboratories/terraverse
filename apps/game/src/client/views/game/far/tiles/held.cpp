// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/held.h"
#include "src/client/views/game/far/tiles/workers.h"
#include "src/shared/base/constants.h"
#include "src/shared/base/exceptions.h"
#include "src/shared/platform/system/log.h"
#include "library/trace/owned.h"
#include "library/trace/trace.h"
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
// Tiles this few levels under their roots are never evicted: what the whole
// planet's drawn with from afar (the Planetarium's from orbit, the far view's
// horizon), a few hundred MB at most. Evicted, zooming out took them all
// again, the planet laid anew (bun perf:planetarium); only fine tiles left
// behind go.
static constexpr s32 KEEP_COARSE = 3;
static constexpr size_t LET_GO_EACH_FRAME = 8;

Held::Held(Opts o) :
	m_tiling(o.tiling),
	m_places(o.places),
	m_budget(o.budget),
	m_stats(o.stats),
	m_driver(o.driver),
	m_owner(std::move(o.owner)),
	m_paint(o.paint),
	m_boxes(o.boxes && o.driver),
	m_grain(o.grain)
{
}

Held::~Held()
{
	trace::disowned(m_owner);
	trace::disowned(m_owner + " on the card");
}

Held::Entry *Held::find(const Key &key)
{
	auto it = m_tiles.find(key);
	return it == m_tiles.end() ? nullptr : &it->second;
}

const Held::Entry *Held::find(const Key &key) const
{
	auto it = m_tiles.find(key);
	return it == m_tiles.end() ? nullptr : &it->second;
}

void Held::report() const
{
	trace::owned(m_owner, m_ram, m_tiles.size());
	trace::owned(m_owner + " on the card", m_bytes - m_ram, m_tiles.size(), trace::Where::Gpu);
}

void Held::letGo()
{
	if (m_letting_go.empty())
		return;
	TF_ZONE("Far view: old tiles let go");
	const size_t n = std::min(m_letting_go.size(), LET_GO_EACH_FRAME);
	m_letting_go.erase(m_letting_go.end() - n, m_letting_go.end());
}

void Held::drop(std::map<Key, Entry>::iterator &it)
{
	m_bytes -= it->second.bytes;
	m_ram -= it->second.ram;
	it = m_tiles.erase(it);
}

bool Held::take(Workers::Result &built)
{
	const TileKey &key = built.key;
	Packed &packed = built.mesh;
	const bool sketch = built.sketch;
	Entry &e = m_tiles[Key(key)];
	m_bytes -= e.bytes;
	m_ram -= e.ram;
	e.bytes = 0;
	e.ram = 0;
	// (what it drew before let go of a few a frame, not here: each its buffers deleted on the card)
	for (auto &part : e.parts)
		m_letting_go.push_back(std::move(part));
	for (auto &q : e.quarters)
		for (auto &part : q)
			m_letting_go.push_back(std::move(part));
	e.parts.clear();
	for (auto &q : e.quarters)
		q.clear();
	std::optional<trace::Zone> made;
	static const u32 MADE_ZONE = trace::intern("Far view: install, buffers made");
	made.emplace(MADE_ZONE);
	e.merged = packed.merged;
	e.own = std::move(packed.own);
	for (u8 q = 0; q < 4; q++)
		e.ranges[q] = { packed.ranges[q].v0, packed.ranges[q].v1, packed.ranges[q].i0, packed.ranges[q].i1 };
	for (size_t p = 0; p < packed.parts.size(); p++) {
		Packed::Part &part = packed.parts[p];
		auto buffer = make_irr<TileBuffer>();
		e.bytes += part.vertices.size() * sizeof(PackedVertex) + part.indices.size() * sizeof(u16);
		buffer->Vertices->Data = std::move(part.vertices);
		buffer->Indices->Data = std::move(part.indices);
		buffer->setBoundingBox(packed.boxes[p]); // (found by the worker)
		buffer->setHardwareMappingHint(scene::EHM_STATIC);
		if (!e.merged)
			e.quarters[part.quarter].push_back(buffer);
		e.parts.push_back(std::move(buffer));
	}
	made.reset();
	if (e.merged) {
		TF_ZONE("Far view: install, quartered");
		quarter(e, packed.quarterBoxes);
	}
	e.ram = e.bytes;
	m_ram += e.ram;
	if (m_boxes) {
		TF_ZONE("Far view: install, boxes");
		e.boxes = Boxes::upload(m_driver, built.relief, built.corners, m_grain);
		e.bytes += e.boxes->bytes(); // (on the card alone)
	}
	m_bytes += e.bytes;
	m_stats.taken(key, sketch, e.bytes);
	if (m_tint) {
		TF_ZONE("Far view: install, painted");
		paint(Key(key), e);
	}
	e.painted = m_tints;
	// on the GPU now, in the install's time, painted: not as it's first
	// drawn, where a burst of new tiles was tens of ms in one frame's draw
	for (const auto &part : e.parts)
		upload(*part);
	for (const auto &q : e.quarters)
		for (const auto &part : q)
			upload(*part); // (their indices: the vertices went with the tile's)
	// on the card alone, unless it may be repainted in place: a tinted Tiles' coarse ones
	// (few, and what stands in while the rest are built again painted: tint())
	if (m_paint == Paint::Never || m_tiling.top(key.face) - key.level >= KEEP_COARSE) {
		TF_ZONE("Far view: install, released");
		release(e);
	}
	const bool first = !e.ready;
	e.ready = true;
	e.sketch = sketch;
	return first;
}

// The stand-ins behind finer tiles cut from their tiles, as many as the frame
// has time for: one missing a frame or two leaves a gap it would only have
// stood behind (a tint's repaint unmade them all at once: 16 ms of copying
// and uploading in one frame)
void Held::quarter(Entry &e, const std::array<aabb3f, 4> &boxes)
{
	// Each quarter its own indices over the tile's own vertices, shared: made
	// as the tile's taken, so a tile split before its children are built
	// stands in behind them at once. Made when first wanted instead (each a
	// copy of its vertices, uploaded, a few a frame), a zoom across a split
	// wanted hundreds in a frame, and each not made yet was a gap to space.
	const TileBuffer &all = *e.parts.front();
	for (s32 q = 0; q < 4; q++) {
		const Entry::Range &r = e.ranges[q];
		if (r.v1 == r.v0)
			continue; // nothing of it there
		auto buffer = make_irr<TileBuffer>();
		buffer->Vertices->drop();
		buffer->Vertices = all.Vertices; // (repainted with the tile: they're its own)
		buffer->Vertices->grab();
		buffer->Indices->Data.assign(all.Indices->Data.begin() + r.i0, all.Indices->Data.begin() + r.i1);
		buffer->setBoundingBox(boxes[q]);
		buffer->setHardwareMappingHint(scene::EHM_STATIC);
		e.bytes += buffer->Indices->Data.size() * sizeof(u16);
		e.quarters[q].push_back(std::move(buffer));
	}
}

bool Held::tint(std::shared_ptr<const Tint> tint)
{
	if (m_paint == Paint::Never && tint)
		throw BaseException("far: " + m_owner + " lets its meshes go once they're on the card, so it can't be tinted (Paint::Tinted)");
	if (!tint && !m_tint)
		return false; // their own colours still: nothing to repaint (each screen the menu went to set none again, every tile repainted and sent to the GPU again)
	m_tint = std::move(tint);
	m_tints++; // every tile out of date: repaint() sweeps over them
	// what's on the card alone can't be repainted: let go of, and built again (from the
	// disk cache) painted as it's taken; the coarse ones, kept, are repainted and stand in
	bool dropped = false;
	for (auto it = m_tiles.begin(); it != m_tiles.end();) {
		Entry &e = it->second;
		if (e.parts.empty() || !e.parts.front()->Vertices->released()) {
			++it;
			continue;
		}
		drop(it);
		dropped = true;
	}
	return dropped;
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

void Held::repaint(const std::vector<Key> &first)
{
	if (m_swept == m_tints)
		return; // (looking over every tile and the clock each, each frame, cost the Planetarium's frames)
	const auto again = [&](const Key &key, Entry &e) {
		if (!e.ready || e.painted == m_tints)
			return true;
		if (!m_budget.room(Budget::Work::Paint))
			return false;
		m_budget.run(Budget::Work::Paint, [&] {
			paint(key, e);
			for (const auto &part : e.parts)
				upload(*part);
		});
		e.painted = m_tints;
		return true;
	};
	// the drawn first: what's on screen changes first
	for (const Key &key : first)
		if (!again(key, m_tiles.at(key)))
			return;
	for (auto &[key, e] : m_tiles)
		if (!again(key, e))
			return;
	m_swept = m_tints; // (a tile installed since is painted as it's installed)
}

size_t Held::unpainted() const
{
	size_t n = 0;
	for (const auto &[key, e] : m_tiles)
		n += e.ready && e.painted != m_tints;
	return n;
}

void Held::paint(const Key &key, Entry &e) const
{
	const Tiling::Vec mid = m_places.of(key).middle;
	for (size_t p = 0; p < e.parts.size(); p++) {
		auto &vertices = e.parts[p]->Vertices->Data;
		const std::vector<video::SColor> &own = e.own.at(p);
		for (size_t i = 0; i < vertices.size(); i++) {
			PackedVertex &v = vertices[i];
			if (!m_tint) {
				v.Color = own[i];
				continue;
			}
			const Tiling::Vec at{ mid.x + v.Pos.X / BS, mid.y + v.Pos.Y / BS, mid.z + v.Pos.Z / BS };
			video::SColor c = (*m_tint)(own[i], at);
			c.setAlpha(own[i].getAlpha()); // (the alpha marks a skirt: far/mesh.cpp)
			v.Color = c;
		}
		e.parts[p]->setDirty(scene::EBT_VERTEX);
	}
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

void Held::upload(TileBuffer &buffer) const
{
	if (!m_driver)
		return; // (it goes to the GPU when it's first drawn)
	TF_ZONE("Far view: upload");
	m_driver->updateHardwareBuffer(buffer.getVertexBuffer());
	m_driver->updateHardwareBuffer(buffer.getIndexBuffer());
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
