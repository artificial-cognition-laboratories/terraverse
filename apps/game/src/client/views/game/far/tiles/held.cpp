// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/held.h"
#include "src/client/views/game/far/tiles/workers.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include "library/platform/trace/trace.h"
#include <IVideoDriver.h>
#include <algorithm>

namespace far {

Held::Held(Opts o) :
	m_tiling(o.tiling),
	m_places(o.places),
	m_budget(o.budget),
	m_stats(o.stats),
	m_driver(o.driver),
	m_owner(std::move(o.owner)),
	m_paint(o.paint),
	m_keep(o.keep),
	m_boxes(o.boxes && o.driver),
	m_grain(o.grain),
	m_shapes(o.shapes)
{
	if (m_boxes && !m_shapes)
		throw BaseException("far: " + m_owner + " holds its tiles as boxes, but has nowhere to put their shapes (Opts::shapes)");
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

Held::Waste Held::waste() const
{
	Waste w = m_gone;
	for (const auto &[key, e] : m_tiles)
		if (e.built) {
			w.built++;
			w.unseen += !e.shown;
			w.unseen_at[std::min<size_t>((size_t)key.level, 15)] += !e.shown;
		}
	return w;
}

void Held::counted(const Key &key, int by)
{
	Key up = key;
	for (s32 i = 0; i < BELOW && up.level < m_tiling.top(up.face); i++) {
		up = Key(up.level + 1, up.x >> 1, up.z >> 1, up.face);
		u32 &n = m_below[up];
		n += by;
		if (n == 0)
			m_below.erase(up);
	}
}

bool Held::take(Workers::Result &built)
{
	const TileKey &key = built.key;
	Packed &packed = built.mesh;
	const bool sketch = built.sketch;
	Entry &e = m_tiles[Key(key)];
	if (sketch && e.ready && !e.sketch)
		return false; // (a sketch finished after the tile itself: the tile's kept)
	if (!sketch && !e.built) {
		e.built = true;
		e.shown = false;
	}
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
	e.crowns.reset();
	if (m_boxes) {
		// its plants in the far arena, drawn with every tile's (batch/batch.h): no buffers of its own, nothing in RAM
		e.crowns = std::make_unique<Crowns>(Crowns::Opts{ .driver = m_driver, .packed = packed });
		e.bytes += e.crowns->bytes();
	}
	e.merged = packed.merged;
	e.own = std::move(packed.own);
	for (u8 q = 0; q < 4; q++)
		e.ranges[q] = { packed.ranges[q].v0, packed.ranges[q].v1, packed.ranges[q].i0, packed.ranges[q].i1 };
	for (size_t p = 0; p < (m_boxes ? 0 : packed.parts.size()); p++) {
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
	if (e.merged && !m_boxes) {
		TF_ZONE("Far view: install, quartered");
		quarter(e, packed.quarterBoxes);
	}
	e.ram = m_boxes ? 0 : e.bytes; // (with boxes, its plants are on the card alone: the far arena)
	m_ram += e.ram;
	if (m_boxes) {
		TF_ZONE("Far view: install, boxes");
		e.boxes = Boxes::upload({ .shapes = *m_shapes, .relief = built.relief, .corners = built.corners, .smooth = built.smooth,
				.grain = m_grain });
		e.bytes += e.boxes->bytes(); // (on the card alone)
	} else if (m_driver) {
		e.plants = PlantsTexture::upload(m_driver, built.plants);
		e.bytes += PlantsTexture::BYTES;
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
	if (first)
		counted(Key(key), 1);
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

void Held::upload(TileBuffer &buffer) const
{
	if (!m_driver)
		return; // (it goes to the GPU when it's first drawn)
	TF_ZONE("Far view: upload");
	m_driver->updateHardwareBuffer(buffer.getVertexBuffer());
	m_driver->updateHardwareBuffer(buffer.getIndexBuffer());
}

} // namespace far
