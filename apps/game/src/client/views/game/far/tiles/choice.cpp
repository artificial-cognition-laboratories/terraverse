// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/choice.h"
#include "src/client/views/game/far/tiles/order.h"
#include "library/platform/trace/trace.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <set>

namespace far {

// A tile drawn whole this near its split (its split distance times this) has
// its children built ahead while the eye's coming down (Eye::ahead), so
// zooming in finds them there, as a globe viewer loads the next level ahead
// of the camera. Built ahead always, a third of the view's tiles asked for
// four children each: the workers never idle, and twice the memory
static constexpr float AHEAD = 1.25f;
static constexpr float STAY_WHOLE = 0.85f;
// How much nearer what's ahead counts than what's behind: LEAN standing, and more by a second's speed over LEAN_SPEED,
// to LEAN_MOST (Eye::speed)
static constexpr float LEAN = 0.3f, LEAN_SPEED = 1000.f, LEAN_MOST = 0.8f;
// Moving faster than this (blocks a second), a tile's sketched first (Generator::sketch); the tile itself is then
// wanted after everything that isn't there at all (its priority this much later)
static constexpr float SKETCH_FASTER = 300.f, SKETCHED_LATER = 1e6f;
// How many levels finer a tile not built yet looks for finer ones to stand in for it.
static constexpr s32 FINER_DEPTH = Held::BELOW; // (what Held counts under each tile)

Choice::Choice(Opts o) :
	m_tiling(o.tiling),
	m_places(o.places),
	m_held(o.held),
	m_water_level(o.water_level),
	m_near(std::move(o.near)),
	m_boxes(o.boxes),
	m_kept_from(o.kept_from)
{
}

const Held::Entry *Choice::ready(const Key &key) const
{
	const Held::Entry *e = m_held.find(key);
	return e && e->ready ? e : nullptr;
}

std::vector<Workers::Job> Choice::choose(const Eye &eye)
{
	m_held.tick();
	{
		const double r = m_tiling.radius(), at = std::hypot(eye.at.x, eye.at.y, eye.at.z);
		m_scale = { (r + m_water_level + 1) / r, at > 0 ? (at + eye.altitude) / at : 1 };
	}
	m_holes = 0;
	m_hole_keys.clear();
	m_unready = 0;
	m_ahead.clear();
	m_draw.clear();
	m_behind.clear();
	m_missing.clear();
	m_sketches.clear();
	std::set<Key> &sketches = m_sketches;
	std::vector<std::pair<float, Key>> want;
	{
		TF_ZONE("Far view: choose");
		for (const TileKey &root : m_tiling.roots())
			if (!choose(Key(root), eye, want)) { // nothing built over some of it, not even its root
				m_holes += m_missing.size();
				m_hole_keys.insert(m_hole_keys.end(), m_missing.begin(), m_missing.end());
				m_missing.clear();
			}
	}

	// the roots, everywhere, before anything: a coarse planet always there to
	// stand in while the eye's own tiles are built (turning never opens holes).
	// Sketched first, all of them, so the whole planet shows in a fraction of
	// the time; then built properly
	TF_ZONE("Far view: roots");
	for (const TileKey &root : m_tiling.roots()) {
		Held::Entry &e = m_held.entry(Key(root));
		e.used = m_held.frame();
		if (e.ready && !e.sketch)
			continue;
		const float first = e.ready ? -1.0f : -2.0f;
		if (!e.ready)
			sketches.insert(Key(root));
		auto again = std::find_if(want.begin(), want.end(), [&](const auto &w) { return w.second == Key(root); });
		if (again != want.end())
			again->first = first; // wanted already: first, now
		else
			want.emplace_back(first, Key(root));
	}
	m_pending = want.size(); // (what's asked for ahead isn't: the view's complete without it)
	{ // in the order they're built (order.h): a preview passing through, else nearest first with stand-ins
		std::vector<std::pair<float, TileKey>> wanted;
		for (const auto &[priority, key] : want)
			wanted.emplace_back(priority, key.tile());
		want.clear();
		for (const auto &[priority, key] : order::of(wanted, m_tiling, eye, [&](const TileKey &k) { return ready(Key(k)) != nullptr; }, m_kept_from))
			want.emplace_back(priority, Key(key));
	}
	std::sort(m_ahead.begin(), m_ahead.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (const auto &a : m_ahead)
		want.push_back(a); // after all that's needed now

	std::vector<Workers::Job> jobs;
	jobs.reserve(want.size());
	for (const auto &w : want)
		jobs.push_back({ w.second.tile(), sketches.count(w.second) > 0 });
	// (what's drawn this frame, marked: Held::waste counts what never was)
	for (const Key &k : m_draw)
		if (Held::Entry *e = m_held.find(k))
			e->shown = true;
	for (const auto &[k, hole] : m_behind)
		if (Held::Entry *e = m_held.find(k))
			e->shown = true;
	m_chosen_for = eye;
	return jobs;
}

bool Choice::still(const Eye &eye) const
{
	if (!m_chosen_for)
		return false;
	const Eye &was = *m_chosen_for;
	constexpr double MOVED = 0.01, TURNED = 1e-5; // blocks; of a unit vector
	const auto off = [](const Tiling::Vec &a, const Tiling::Vec &b) {
		return std::max({ std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.z - b.z) });
	};
	return off(eye.at, was.at) < MOVED && std::abs(eye.altitude - was.altitude) < MOVED
			&& eye.cut == was.cut && eye.range == was.range && eye.split == was.split && eye.hold == was.hold && eye.keep_fine == was.keep_fine
			&& eye.hurried == was.hurried && eye.ahead == was.ahead
			&& off(eye.heading, was.heading) < TURNED && off(eye.look, was.look) < TURNED
			&& off(eye.right, was.right) < TURNED && off(eye.upward, was.upward) < TURNED
			&& eye.wide == was.wide && eye.high == was.high;
}

std::vector<Drawn> Choice::behind() const
{
	std::vector<Drawn> out;
	out.reserve(m_behind.size());
	static const std::vector<irr_ptr<TileBuffer>> none;
	for (const auto &[key, hole] : m_behind) {
		const Held::Entry *e = m_held.find(key);
		if (!e)
			continue; // dropped since it was chosen (tint()): the next update chooses again
		// its mesh (its plants, with boxes) only over a whole quarter: over a smaller hole its quarter's plants stood
		// round it, against the sky
		const bool quarter = hole.level == key.level - 1;
		const int q = quarterOf(key, hole);
		out.push_back({ key.tile(), m_places.of(key).middle, quarter ? e->quarters[q] : none, hole.tile(), e->boxes.get(),
				e->plants.get(), quarter && e->crowns ? &e->crowns->quarter(q) : nullptr,
				quarter && e->crowns ? e->crowns->quarterBox(q) : aabb3f(v3f(0)) });
	}
	return out;
}

std::vector<Drawn> Choice::drawn() const
{
	std::vector<Drawn> out;
	out.reserve(m_draw.size());
	for (const Key &key : m_draw) {
		const Held::Entry *e = m_held.find(key);
		if (!e)
			continue; // dropped since it was chosen (tint()): the next update chooses again
		out.push_back({ key.tile(), m_places.of(key).middle, e->parts, std::nullopt, e->boxes.get(), e->plants.get(),
				e->crowns ? &e->crowns->whole() : nullptr, e->crowns ? e->crowns->box() : aabb3f(v3f(0)), e->crowns.get() });
	}
	return out;
}

float Choice::distance(const Places::Place &at, const Eye &eye) const
{
	const Tiling::Vec &p = at.middle;
	const double k = m_scale.sea;
	const double d = std::hypot(p.x * k - eye.at.x, p.y * k - eye.at.y, p.z * k - eye.at.z);
	return (float)std::max(d - at.half, 0.0);
}

Choice::Sight Choice::sight(const Places::Place &place, const Eye &eye) const
{
	if (eye.wide <= 0)
		return Sight::All;
	// The tile as a ball round its middle, half its diagonal wide, at the sea
	// and RELIEF over it (its land is between), against the four sides of
	// what the eye sees: a side through the eye, square to n, inside where
	// v · n ≤ 0 (v from the eye). A circle round the screen took in its
	// corners' worth all round it
	const double up = m_scale.up;
	const Tiling::Vec &m = place.middle;
	const double mr = std::hypot(m.x, m.y, m.z), half = place.half;
	const auto dot = [](const Tiling::Vec &a, double x, double y, double z) { return a.x * x + a.y * y + a.z * z; };
	// (all of it: both balls wholly inside every side, so what's between them too, the view being convex)
	const double nw = std::sqrt(1 + (double)eye.wide * eye.wide), nh = std::sqrt(1 + (double)eye.high * eye.high);
	bool some = false, all = true;
	for (const double h : { 0.0, RELIEF }) {
		const double k = (mr + h) / mr;
		const double vx = m.x * k - eye.at.x * up, vy = m.y * k - eye.at.y * up, vz = m.z * k - eye.at.z * up;
		const double ahead = dot(eye.look, vx, vy, vz), across = dot(eye.right, vx, vy, vz), above = dot(eye.upward, vx, vy, vz);
		// each side's (v · n) · |n|, n = (±side − look · tan); |n| = √(1 + tan²)
		const double side = std::abs(across) - ahead * eye.wide, top = std::abs(above) - ahead * eye.high;
		some |= side <= half * nw && top <= half * nh;
		all &= side <= -half * nw && top <= -half * nh;
	}
	return all ? Sight::All : some ? Sight::Some : Sight::None;
}

bool Choice::choose(const Key &key, const Eye &eye, std::vector<std::pair<float, Key>> &want, Sight was)
{
	std::vector<Key> &draw = m_draw;
	const u32 frame = m_held.frame();
	if (!m_tiling.within(key.tile()))
		return true; // past its region's grid: nothing there
	const Places::Place &place = m_places.of(key);
	float d = distance(place, eye);
	if (d > eye.range)
		return true; // beyond the eye's reach: nothing to draw
	const Sight sight = was == Sight::All ? Sight::All : this->sight(place, eye);
	if (sight == Sight::None)
		return true; // off screen: nothing to draw (drawn, a coarse planet's worth of it went to the GPU each frame)
	// Within the near world's range as fine as at its edge: what it hasn't loaded
	// yet shows this, a column at a time (far/mask.h), and must be the ground's
	// own shape, not the coarse planet's cells.
	// high up, a tile's size on screen goes by how far it is through the air
	float seen = std::sqrt(d * d + eye.altitude * eye.altitude);
	// (once whole a tile stays whole a little longer: on the line, it flipped between two details)
	Held::Entry *held = m_held.find(key);
	const float stay = held && held->whole == frame - 1 ? STAY_WHOLE : 1.0f;
	const float within = (float)key.tile().span() * eye.split * std::pow(eye.hold, (float)key.level); // (Eye::hold)
	bool split = key.level > 0 && seen - eye.cut < within * stay;

	if (!split) {
		Held::Entry &e = held ? *held : m_held.entry(key);
		e.used = frame;
		const Tiling::Vec &m = place.middle;
		const double to[3] = { m.x - eye.at.x, m.y - eye.at.y, m.z - eye.at.z };
		const double len = std::max(1.0, std::hypot(to[0], to[1], to[2]));
		const double ahead = (to[0] * eye.heading.x + to[1] * eye.heading.y + to[2] * eye.heading.z) / len;
		// a limited stand-in (the game's): by blocks, nearest first, its stand-ins
		// put before it (order.h). Any stand-in (the Planetarium's, zooming): by its
		// own spans, coarse before fine everywhere, each level a step of the zoom
		// (leaning more the faster it goes: flying fast, what's behind is as near as it'll be, what's ahead
		// is coming)
		const float lean = std::clamp(LEAN + eye.speed / LEAN_SPEED, LEAN, LEAN_MOST);
		const float away = d * (float)(1 - lean * ahead);
		const float priority = eye.stand_in > 0 ? away : away / (float)key.tile().span();
		if (e.ready) {
			e.whole = frame;
			draw.push_back(key);
			// a sketch: the tile itself after everything wanted that isn't there at all
			if (e.sketch)
				want.emplace_back(priority + SKETCHED_LATER, key);
			// near splitting: its children asked for ahead, after all that's needed
			if (eye.ahead && key.level > 0 && seen - eye.cut < within * AHEAD)
				for (s32 c = 0; c < 4; c++) {
					const Key child = key.child(c);
					if (!ready(child) && Choice::seen(child.tile(), eye))
						m_ahead.emplace_back(d / (float)child.tile().span(), child);
				}
			return true;
		}
		// the near world's own (all of it loaded there): neither built nor stood in for
		if (key.level == 0 && m_near && m_near(key.tile()))
			return true;
		want.emplace_back(priority, key);
		// moving fast, sketched first (its land read only where its lines cross: a tenth of a tile's), the tile itself after
		if (eye.speed > SKETCH_FASTER)
			m_sketches.insert(key);
		// meanwhile, finer tiles from before, if all of them are there
		size_t mark = draw.size();
		// (standing in behind them, a coarser tile needn't have all of them:
		// what's there is kept, and it shows only through the rest)
		// (no deeper than FINER_DEPTH: kept looking past a missing one, with
		// keep_fine, a coarse planet not there yet was a search of every tile
		// under it to the finest, millions a frame; sprint 114)
		std::function<bool(const Key &, s32)> finer = [&](const Key &k, s32 depth) {
			if (k.level == 0 || depth == FINER_DEPTH || m_held.readyBelow(k) == 0)
				return false;
			bool all = true;
			for (s32 c = 0; c < 4 && (all || eye.keep_fine); c++) {
				const Key child = k.child(c);
				if (Held::Entry *ce = m_held.find(child); ce && ce->ready) {
					ce->used = frame;
					draw.push_back(child);
				} else if (!finer(child, depth + 1)) {
					all = false;
				}
			}
			return all;
		};
		if (finer(key, 0))
			return true;
		if (!eye.keep_fine)
			draw.resize(mark);
		m_missing.push_back(key);
		return false;
	}

	size_t mark = draw.size();
	const size_t behind_mark = m_behind.size(), missing_mark = m_missing.size();
	bool all = true;
	for (s32 c = 0; c < 4; c++)
		all &= choose(key.child(c), eye, want, sight);
	if (all)
		return true;
	const bool none_under = draw.size() == mark && m_behind.size() == behind_mark;
	// a finer tile isn't there yet: this one stands in for all four
	Held::Entry *e = m_held.find(key);
	if (e && e->ready && eye.keep_fine && none_under) {
		// nothing finer there at all: itself, whole
		m_missing.resize(missing_mark);
		draw.push_back(key);
		e->used = frame;
		return true;
	}
	if (e && e->ready && eye.keep_fine) {
		// behind the finer ones that are there, so only the hole shows it: swapped
		// for them, a whole view flashed coarse for each new tile. Only its
		// quarters over the holes: the rest of it, at its own coarser heights,
		// showed past the finer land's edge, a block of it above or below the ground.
		// And only over the holes themselves (the finest missing), however coarse it is: over its whole quarter
		// near the eye, a coarse cell's heights (a hill top's, hundreds of blocks across) stood as a slab against
		// the sky. Without boxes to clip (its mesh's quarters), over its quarters. (Each hole a draw of only the
		// blocks of boxes under it: View::boxes.)
		e->used = frame;
		std::array<bool, 4> whole{};
		for (size_t i = missing_mark; i < m_missing.size(); i++) {
			const s32 q = quarterOf(key, m_missing[i]);
			if (!m_boxes) {
				if (!whole[q])
					m_behind.emplace_back(key, key.child(q));
				whole[q] = true;
			} else {
				m_behind.emplace_back(key, m_missing[i]);
			}
			const Held::Entry::Range &r = e->ranges[q];
			m_unready += e->quarters[q].empty() && r.v1 > r.v0 && !m_boxes; // land there, nothing to draw it with: a gap
		}
		m_missing.resize(missing_mark);
		return true;
	}
	if (e && e->ready) {
		draw.resize(mark);
		m_behind.resize(behind_mark);
		m_missing.resize(missing_mark);
		draw.push_back(key);
		e->used = frame;
		return true;
	}
	if (none_under) {
		// nothing at all drawn under it: missing whole (one stand-in's draw, not one for each finest tile)
		m_missing.resize(missing_mark);
		m_missing.push_back(key);
	}
	return false;
}

s32 Choice::quarterOf(const Key &key, const Key &under)
{
	// its quarter: the child of `key` that `under` (finer) lies in
	const s32 down = key.level - 1 - under.level;
	return ((under.x >> down) & 1) | ((under.z >> down) & 1) << 1;
}


} // namespace far
