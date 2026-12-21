// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/physics/src/rigid/ground.h"
#include "library/universe/physics/src/rigid/shapes.h"
#include "library/platform/trace/trace.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <algorithm>
#include <cmath>
#include <tuple>

namespace physics::detail {

namespace {

void merge(std::vector<aabb3f> &boxes);
s64 key(v3s16 b);

} // namespace

Ground::Ground(Opts o) : m_opts(std::move(o)) {}

Ground::~Ground()
{
	for (auto &[k, g] : m_blocks)
		forget(g);
	for (auto &f : abandoned)
		f.wait(); // (they read the hulls, gone with us)
}

void Ground::sweep()
{
	reap();
	for (auto it = m_blocks.begin(); it != m_blocks.end();) {
		if (++it->second.unused > 120) { // two seconds needed by nothing
			forget(it->second);
			it = m_blocks.erase(it);
		} else {
			++it;
		}
	}
}

void Ground::changed(v3s16 block)
{
	auto it = m_blocks.find(key(block));
	if (it == m_blocks.end())
		return;
	// made again on a worker, the old standing in till then
	Block &g = it->second;
	if (g.making.valid()) {
		if (!g.stale) { // never built: started again from scratch
			forget(g);
			m_blocks.erase(it);
			return;
		}
		abandoned.push_back(std::move(g.making));
	}
	g.stale = true;
}

const char *Ground::state(v3s16 block) const
{
	auto it = m_blocks.find(key(block));
	return it == m_blocks.end() ? "not built" : it->second.body.IsInvalid() ? "empty" : "built";
}

// The block built (if it isn't), kept a while longer; false: not
// loaded, or its shape's still being made. Changed ground stands as it
// was till its new shape's made (sprint 107: footprints and fills
// changed the block underfoot four times a second, and each time it
// was read and built again in the step, up to 50 ms)
bool Ground::at(v3s16 block, Want want)
{
	auto it = m_blocks.find(key(block));
	if (it == m_blocks.end()) {
		std::optional<World::Opts::GroundRead> read = readOf(block, want);
		if (!read)
			return false;
		Block &g = m_blocks[key(block)];
		if (want == Want::NOW) {
			GroundParts parts = (*read)();
			if (RefConst<Shape> shape = parts.empty() ? RefConst<Shape>() : shapeOf(parts))
				g.body = add(block, shape);
			return true;
		}
		// (a block started ahead but not needed yet: an empty entry
		// marks it seen, its shape comes later)
		make(g, std::move(*read));
		return false;
	}
	Block &g = it->second;
	g.unused = 0;
	if (g.stale && !g.making.valid()) {
		if (std::optional<World::Opts::GroundRead> read = readOf(block, Want::AHEAD))
			make(g, std::move(*read));
		return true; // (unloaded since: it stays as it was)
	}
	if (!g.making.valid())
		return true;
	if ((want == Want::AHEAD || g.stale) && g.making.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		return g.stale;
	making--;
	RefConst<Shape> shape = g.making.get(); // (a worker's throw is rethrown here)
	drop(g);
	g.body = shape ? add(block, shape) : BodyID();
	if (g.stale) {
		g.stale = false;
		// what may have stood on it looks again
		m_opts.wake();
	}
	return true;
}

// A block's ground, to be worked out (the map's read here, this thread's).
// Only so much is read ahead a step; what's needed now always is. None:
// not read (not loaded, or not this step)
std::optional<World::Opts::GroundRead> Ground::readOf(v3s16 block, Want want)
{
	const bool split = (bool)m_opts.world.read;
	if (want == Want::AHEAD && (making >= (split ? MAKING_AHEAD_SPLIT : MAKING_AHEAD)
			|| reads_ahead >= (split ? READS_AHEAD_SPLIT : 1)))
		return std::nullopt;
	if (want == Want::AHEAD)
		reads_ahead++;
	TF_ZONE("Physics: ground read");
	if (split)
		return m_opts.world.read(block);
	std::optional<GroundParts> parts = m_opts.world.ground(block);
	if (!parts)
		return std::nullopt;
	return [parts = std::move(*parts)]() { return parts; };
}

// Its shape made on a worker, the read worked out there too (none: nothing solid's left in it)
void Ground::make(Block &g, World::Opts::GroundRead read)
{
	making++;
	auto job = std::make_shared<std::packaged_task<RefConst<Shape>()>>([this, read = std::move(read)]() {
		TF_ZONE("Physics: ground shape");
		GroundParts parts = read();
		return parts.empty() ? RefConst<Shape>() : shapeOf(parts);
	});
	g.making = job->get_future();
	// (a job its spawner drops unrun breaks its promise: the future's ready, and empty)
	if (m_opts.world.spawn)
		m_opts.world.spawn([job] { (*job)(); });
	else
		(*job)();
}

// A block's ground leaves: its body, or the shape it was waiting for.
void Ground::forget(Block &g)
{
	drop(g);
	if (g.making.valid())
		abandoned.push_back(std::move(g.making));
}

void Ground::reap()
{
	for (auto it = abandoned.begin(); it != abandoned.end();) {
		if (it->wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
			making--;
			it = abandoned.erase(it);
		} else {
			++it;
		}
	}
}

void Ground::slopes(std::vector<aabb3f> &boxes, std::vector<std::pair<Vec3, Ref<ShapeSettings>>> &parts)
{
	{
		std::lock_guard lock(hulls_lock);
		if (hulls.size() > 50000)
			hulls.clear(); // a bound, not a policy: rebuilt as it's needed
	}
	// a 45° staircase of 16 steps overfills by 1/32 of a node
	constexpr float OVERFILL = 0.06f;
	std::map<std::tuple<int, int, int>, std::vector<size_t>> by_node;
	for (size_t i = 0; i < boxes.size(); i++) {
		const v3f c = boxes[i].getCenter();
		by_node[{ (int)std::floor(c.X + 0.5f), (int)std::floor(c.Y + 0.5f), (int)std::floor(c.Z + 0.5f) }].push_back(i);
	}
	std::vector<bool> gone(boxes.size());
	for (const auto &[n, in] : by_node) {
		if (in.size() < 3)
			continue; // a block, a slab, a step: boxes are its shape
		const Vec3 at((float)std::get<0>(n), (float)std::get<1>(n), (float)std::get<2>(n));
		// its slices from its centre, in 32nds (a sixteenth's half: box centres)
		std::string key;
		key.reserve(in.size() * 12);
		for (size_t i : in) {
			const aabb3f &b = boxes[i];
			for (float v : { b.MinEdge.X - at.GetX(), b.MinEdge.Y - at.GetY(), b.MinEdge.Z - at.GetZ(),
					b.MaxEdge.X - at.GetX(), b.MaxEdge.Y - at.GetY(), b.MaxEdge.Z - at.GetZ() })
			{
				const s16 q = s16(std::lround(v * 32)); // a box may run along a row of nodes
				key.push_back(char(q & 0xff));
				key.push_back(char(q >> 8));
			}
		}
		{
			std::lock_guard lock(hulls_lock);
			if (auto hit = hulls.find(key); hit != hulls.end()) {
				if (hit->second) {
					parts.push_back({ at, hit->second });
					for (size_t i : in)
						gone[i] = true;
				}
				continue;
			}
		}
		Array<Vec3> points;
		float filled = 0;
		for (size_t i : in) {
			const aabb3f &b = boxes[i];
			filled += shapes::volume(b);
			for (int k = 0; k < 8; k++)
				points.push_back(Vec3(k & 1 ? b.MaxEdge.X : b.MinEdge.X, k & 2 ? b.MaxEdge.Y : b.MinEdge.Y,
						k & 4 ? b.MaxEdge.Z : b.MinEdge.Z) - at);
		}
		Ref<ConvexHullShapeSettings> hull = new ConvexHullShapeSettings(points, 0.f);
		ShapeSettings::ShapeResult r = hull->Create();
		// one that fills its hull is a box (or boxes) already: merged
		// with its neighbours, it has no seams to catch on
		const float hull_volume = r.HasError() ? 0 : r.Get()->GetVolume();
		std::lock_guard lock(hulls_lock);
		if (r.HasError() || hull_volume < filled + 1e-4f || hull_volume > filled + OVERFILL) {
			hulls[key] = nullptr;
			continue;
		}
		hulls[key] = hull;
		parts.push_back({ at, Ref<ShapeSettings>(hull) });
		for (size_t i : in)
			gone[i] = true;
	}
	std::vector<aabb3f> kept;
	for (size_t i = 0; i < boxes.size(); i++)
		if (!gone[i])
			kept.push_back(boxes[i]);
	boxes = std::move(kept);
}

// A block's ground as one shape, from its parts (not none). Made on a
// worker: touches nothing but `hulls`, under its lock
RefConst<Shape> Ground::shapeOf(GroundParts &ground)
{
	TF_ZONE("Physics: ground built");
	std::vector<std::pair<Vec3, Ref<ShapeSettings>>> parts;
	slopes(ground.boxes, parts);
	merge(ground.boxes);
	for (const aabb3f &b : ground.boxes)
		parts.push_back({ vec(b.getCenter()), shapes::box(b, 1000) });
	for (const GroundParts::Solid &solid : ground.solids)
		if (Ref<ShapeSettings> hull = solidOf(solid.points))
			parts.push_back({ vec(solid.at), hull });
	if (parts.empty())
		return RefConst<Shape>();
	return shapes::compound(parts);
}

// A solid's hull, made once for each shape it comes in (natural ground is a few shapes many
// times, as slopes' hulls are); none for one with nothing in it.
Ref<ShapeSettings> Ground::solidOf(const std::vector<v3f> &points)
{
	std::string key = "s"; // (apart from slopes' keys)
	key.reserve(1 + points.size() * 6);
	for (const v3f &p : points)
		for (float v : { p.X, p.Y, p.Z }) {
			const s16 q = s16(std::lround(v * 512));
			key.push_back(char(q & 0xff));
			key.push_back(char(q >> 8));
		}
	{
		std::lock_guard lock(hulls_lock);
		if (auto hit = hulls.find(key); hit != hulls.end())
			return hit->second;
	}
	Array<Vec3> at;
	aabb3f bounds(points.at(0));
	for (const v3f &p : points) {
		at.push_back(vec(p));
		bounds.addInternalPoint(p);
	}
	Ref<ConvexHullShapeSettings> hull = new ConvexHullShapeSettings(at, 0.f);
	ShapeSettings::ShapeResult r = hull->Create();
	Ref<ShapeSettings> made(hull.GetPtr());
	if (r.HasError()) {
		// a sliver (the field a hair over the base) is no solid: nothing to meet
		const v3f e = bounds.getExtent();
		if (std::min({ e.X, e.Y, e.Z }) > 1e-3f)
			throw PhysicsError("physics: natural ground's solid can't be made: " + std::string(r.GetError().c_str()));
		made = nullptr;
	}
	std::lock_guard lock(hulls_lock);
	hulls[key] = made;
	return made;
}

BodyID Ground::add(v3s16 block, RefConst<Shape> shape)
{
	BodyCreationSettings s(shape, RVec3(block.X * BLOCK, block.Y * BLOCK, block.Z * BLOCK),
			JPH::Quat::sIdentity(), EMotionType::Static, m_opts.layer);
	s.mFriction = 0.7f;
	const BodyID b = m_opts.bodies.CreateAndAddBody(s, EActivation::DontActivate);
	if (b.IsInvalid())
		throw PhysicsError("physics: too many bodies");
	return b;
}

void Ground::drop(Block &g)
{
	if (g.body.IsInvalid())
		return;
	m_opts.bodies.RemoveBody(g.body);
	m_opts.bodies.DestroyBody(g.body);
}

namespace {

// Boxes side by side that would make one box made one: first along x,
// then those rows along z. The ground's 16³ blocks would be thousands of
// boxes (shaped ground is each node in sixteenth slices), and a body
// sliding over a seam between boxes can catch on its edge.
void merge(std::vector<aabb3f> &boxes)
{
	constexpr float E = 1e-4f;
	auto near = [](float a, float b) { return std::fabs(a - b) < E; };
	// along axis `a`, boxes the same across the other two (`b`, `c`) joined end to end
	auto along = [&](int a, int b, int c) {
		std::sort(boxes.begin(), boxes.end(), [&](const aabb3f &p, const aabb3f &q) {
			return std::tie(p.MinEdge[b], p.MinEdge[c], p.MaxEdge[b], p.MaxEdge[c], p.MinEdge[a])
					< std::tie(q.MinEdge[b], q.MinEdge[c], q.MaxEdge[b], q.MaxEdge[c], q.MinEdge[a]);
		});
		std::vector<aabb3f> out;
		for (const aabb3f &x : boxes) {
			if (!out.empty()) {
				aabb3f &last = out.back();
				if (near(last.MinEdge[b], x.MinEdge[b]) && near(last.MaxEdge[b], x.MaxEdge[b])
						&& near(last.MinEdge[c], x.MinEdge[c]) && near(last.MaxEdge[c], x.MaxEdge[c])
						&& near(last.MaxEdge[a], x.MinEdge[a])) {
					last.MaxEdge[a] = x.MaxEdge[a];
					continue;
				}
			}
			out.push_back(x);
		}
		boxes = std::move(out);
	};
	along(0, 1, 2);
	along(2, 1, 0);
}

s64 key(v3s16 b)
{
	return ((s64)(b.X & 0xFFFF) << 32) | ((s64)(b.Y & 0xFFFF) << 16) | (s64)(b.Z & 0xFFFF);
}

} // namespace

} // namespace physics::detail
