// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/touch.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/util/math/numeric.h"
#include <algorithm>

namespace plants {

namespace {


} // namespace

void Touch::step(const std::vector<Standing> &standing, ClientMap &map, v3s16 offset, const std::vector<Body> &bodies, float dtime)
{
	TF_ZONE("Plants bend");
	// the last frame's springs, stepped on the job's thread while it was drawn: taken in, then who's bent decided
	// here (it reads the map and the catalogue), then this frame's stepped there. Not done yet (a thicket a herd's
	// walking through): never waited for, which held the frame for them (3 s a frame, 2026-12-21); the plants stand
	// as they are this frame, and its time's owed to the next, no more than OWED_MOST (a stall never flings them)
	m_owed = std::min(m_owed + dtime, OWED_MOST);
	if (!m_runner.idle()) {
		trace::count("Plants: bend frames skipped [#]", 1, trace::Fold::Sum);
		return;
	}
	m_runner.wait(); // (done: only rethrows what it threw)
	dtime = m_owed;
	m_owed = 0;
	std::unordered_map<v3s16, Bent> kept;
	size_t bones = 0;
	for (const Standing &p : standing) {
		const auto had = m_bent.find(p.foot);
		const Catalogue::Kind kind = p.sprig.crown() ? Catalogue::Kind::Crown : Catalogue::Kind::Whole;
		// (a crown is bent by players only: see Who)
		const auto bends = [&](const Body &body) { return kind != Catalogue::Kind::Crown || body.who == Who::Player; };
		bool close = false;
		for (const Body &body : bodies)
			close = close || (bends(body) && (intToFloat(p.foot, 1) - body.feet).getLengthSQ() < BRUSHED * BRUSHED);
		if (!close && had == m_bent.end())
			continue;
		const std::optional<core::matrix4> world = Found::worldOf(p, map, offset);
		core::matrix4 inverse;
		if (!world || !world->getInverse(inverse))
			continue;
		// the bodies in its own space (blocks from its foot's floor)
		std::vector<flora::bend::Body> local;
		for (const Body &body : bodies) {
			if (!bends(body))
				continue;
			v3f a = (body.feet + v3f(0, body.radius, 0) - intToFloat(offset, 1)) * BS;
			v3f b = (body.feet + v3f(0, std::max(body.radius, body.height - body.radius), 0) - intToFloat(offset, 1)) * BS;
			inverse.transformVect(a);
			inverse.transformVect(b);
			local.push_back({ { a.X, a.Y, a.Z }, { b.X, b.Y, b.Z }, body.radius });
		}
		if (had != m_bent.end()) {
			// kept while it moves, or while a body's in reach of its bones (leant on, at rest): not for as long as one's
			// within BRUSHED, which kept every plant a walker had passed bent, a jungle's dozens of them (sprint 131)
			bool touched = false;
			for (const flora::bend::Body &body : local)
				touched = touched || had->second.near(body);
			if (!had->second.resting() || touched) {
				had->second.collect();
				had->second.feel(std::move(local));
				bones += had->second.made().bones.size();
				kept.emplace(p.foot, std::move(had->second));
			}
			continue;
		}
		// (bent on the GPU: where it can't be, nothing's bent)
		if (!o.catalogue.bent())
			continue;
		std::optional<Catalogue::Held> held = o.catalogue.held(p.sprig.forest, p.sprig.id, kind, 16, p.picked);
		if (!held || held->made->bones.empty())
			continue;
		const Catalogue::Made &made = *held->made;
		// (its box first: a plant's bent only once a body's in reach of it)
		bool touches = false;
		for (const flora::bend::Body &body : local) {
			aabb3f reach(v3f(body.a[0], body.a[1], body.a[2]));
			reach.addInternalPoint(v3f(body.b[0], body.b[1], body.b[2]));
			reach.MinEdge -= v3f(body.radius);
			reach.MaxEdge += v3f(body.radius);
			touches = touches || reach.intersectsWithBox(made.box);
		}
		if (!touches)
			continue;
		Bent fresh(std::move(*held), o.driver, "plants:bent:" + std::to_string(m_named++));
		fresh.feel(std::move(local));
		bones += fresh.made().bones.size();
		kept.emplace(p.foot, std::move(fresh));
	}
	m_bent.swap(kept);
	// what the springs will cost: each bent plant's bones, each against the bodies near it
	trace::count("Plants: bent [#]", (double)m_bent.size(), trace::Fold::Last);
	trace::count("Plants: bones springing [#]", (double)bones, trace::Fold::Last);
	trace::count("Plants: bodies near [#]", (double)bodies.size(), trace::Fold::Last);
	if (!m_bent.empty())
		m_runner.start([this, dtime] {
			TF_ZONE("Plants bend: springs");
			for (auto &[foot, bent] : m_bent)
				bent.step(dtime);
		});
}

Bent *Touch::at(v3s16 foot)
{
	const auto found = m_bent.find(foot);
	return found == m_bent.end() ? nullptr : &found->second;
}

} // namespace plants
