// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/plants/touch.h"
#include "library/trace/trace.h"
#include "src/shared/base/constants.h"
#include "src/shared/util/math/numeric.h"
#include <algorithm>

namespace plants {

namespace {

const float BRUSHED = 24; // nodes from a body a plant's foot may be and still be bent by it (a tree's crown reaches)

} // namespace

void Touch::step(const std::vector<Standing> &standing, ClientMap &map, v3s16 offset, const std::vector<Body> &bodies, float dtime)
{
	TF_ZONE("Plants bend");
	// the last frame's springs, stepped on the job's thread while it was drawn: taken in, then who's bent decided
	// here (it reads the map and the catalogue), then this frame's stepped there
	m_runner.wait();
	std::unordered_map<v3s16, Bent> kept;
	for (const Standing &p : standing) {
		const auto had = m_bent.find(p.foot);
		bool close = false;
		for (const Body &body : bodies)
			close = close || (intToFloat(p.foot, 1) - body.feet).getLengthSQ() < BRUSHED * BRUSHED;
		if (!close && had == m_bent.end())
			continue;
		const std::optional<core::matrix4> world = Found::worldOf(p, map, offset);
		core::matrix4 inverse;
		if (!world || !world->getInverse(inverse))
			continue;
		// the bodies in its own space (blocks from its foot's floor)
		std::vector<flora::bend::Body> local;
		for (const Body &body : bodies) {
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
				kept.emplace(p.foot, std::move(had->second));
			}
			continue;
		}
		const Catalogue::Kind kind = p.sprig.crown() ? Catalogue::Kind::Crown : Catalogue::Kind::Whole;
		// (bent on the GPU: where it can't be, nothing's bent)
		if (!o.catalogue.bent())
			continue;
		std::optional<Catalogue::Held> held = o.catalogue.held(p.sprig.forest, p.sprig.id, kind, 16);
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
		kept.emplace(p.foot, std::move(fresh));
	}
	m_bent.swap(kept);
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
