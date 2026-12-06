// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/tiles/choice.h"
#include "src/client/views/game/far/tiles/order.h"
#include "library/trace/trace.h"
#include <algorithm>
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
// How many levels finer a tile not built yet looks for finer ones to stand in for it.
static constexpr s32 FINER_DEPTH = 3;
// a stand-in no wider than this share of its distance from the eye, whatever Eye::stand_in says (fits)
static constexpr float FAR_STAND_IN = 0.5f;

Choice::Choice(Opts o) :
	m_tiling(o.tiling),
	m_places(o.places),
	m_held(o.held),
	m_water_level(o.water_level)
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
	m_holes = 0;
	m_unready = 0;
	m_ahead.clear();
	m_draw.clear();
	m_behind.clear();
	std::vector<std::pair<float, Key>> want;
	{
		TF_ZONE("Far view: choose");
		for (const TileKey &root : m_tiling.roots())
			m_holes += !choose(Key(root), eye, want); // nothing built there, not even its root
	}

	// the roots, everywhere, before anything: a coarse planet always there to
	// stand in while the eye's own tiles are built (turning never opens holes).
	// Sketched first, all of them, so the whole planet shows in a fraction of
	// the time; then built properly
	TF_ZONE("Far view: roots");
	std::set<Key> sketches;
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
		for (const auto &[priority, key] : order::of(wanted, m_tiling, eye, [&](const TileKey &k) { return ready(Key(k)) != nullptr; }))
			want.emplace_back(priority, Key(key));
	}
	std::sort(m_ahead.begin(), m_ahead.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (const auto &a : m_ahead)
		want.push_back(a); // after all that's needed now

	std::vector<Workers::Job> jobs;
	jobs.reserve(want.size());
	for (const auto &w : want)
		jobs.push_back({ w.second.tile(), sketches.count(w.second) > 0 });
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
			&& eye.cut == was.cut && eye.range == was.range && eye.split == was.split && eye.keep_fine == was.keep_fine
			&& eye.hurried == was.hurried && eye.ahead == was.ahead
			&& off(eye.heading, was.heading) < TURNED && off(eye.look, was.look) < TURNED
			&& off(eye.right, was.right) < TURNED && off(eye.upward, was.upward) < TURNED
			&& eye.wide == was.wide && eye.high == was.high;
}

std::vector<Drawn> Choice::behind() const
{
	std::vector<Drawn> out;
	out.reserve(m_behind.size());
	for (const auto &[key, child] : m_behind) {
		const Held::Entry *e = m_held.find(key);
		if (!e)
			continue; // dropped since it was chosen (tint()): the next update chooses again
		out.push_back({ key.tile(), m_places.of(key).middle, e->quarters[child], key.child(child).tile(), e->boxes.get() });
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
		out.push_back({ key.tile(), m_places.of(key).middle, e->parts, std::nullopt, e->boxes.get() });
	}
	return out;
}

float Choice::distance(const TileKey &key, const Eye &eye) const
{
	const Places::Place &at = m_places.of(Key(key));
	const Tiling::Vec &p = at.middle;
	const double r = m_tiling.radius(), sea = r + m_water_level + 1;
	const double d = std::hypot(p.x * sea / r - eye.at.x, p.y * sea / r - eye.at.y, p.z * sea / r - eye.at.z);
	return (float)std::max(d - at.half, 0.0);
}

bool Choice::seen(const TileKey &key, const Eye &eye) const
{
	if (eye.wide <= 0)
		return true;
	// The tile as a ball round its middle, half its diagonal wide, at the sea
	// and RELIEF over it (its land is between), against the four sides of
	// what the eye sees: a side through the eye, square to n, inside where
	// v · n ≤ 0 (v from the eye). A circle round the screen took in its
	// corners' worth all round it
	const double r = std::hypot(eye.at.x, eye.at.y, eye.at.z), up = (r + eye.altitude) / r;
	const Places::Place &place = m_places.of(Key(key));
	const Tiling::Vec &m = place.middle;
	const double mr = std::hypot(m.x, m.y, m.z), half = place.half;
	const auto dot = [](const Tiling::Vec &a, double x, double y, double z) { return a.x * x + a.y * y + a.z * z; };
	for (const double h : { 0.0, RELIEF }) {
		const double k = (mr + h) / mr;
		const double vx = m.x * k - eye.at.x * up, vy = m.y * k - eye.at.y * up, vz = m.z * k - eye.at.z * up;
		const double ahead = dot(eye.look, vx, vy, vz), across = dot(eye.right, vx, vy, vz), above = dot(eye.upward, vx, vy, vz);
		// each side's (v · n) · |n|, n = (±side − look · tan); |n| = √(1 + tan²)
		const double nw = std::sqrt(1 + (double)eye.wide * eye.wide), nh = std::sqrt(1 + (double)eye.high * eye.high);
		if (std::abs(across) - ahead * eye.wide <= half * nw && std::abs(above) - ahead * eye.high <= half * nh)
			return true;
	}
	return false;
}

bool Choice::choose(const Key &key, const Eye &eye, std::vector<std::pair<float, Key>> &want)
{
	std::vector<Key> &draw = m_draw;
	const u32 frame = m_held.frame();
	if (!m_tiling.within(key.tile()))
		return true; // past its region's grid: nothing there
	float d = distance(key.tile(), eye);
	if (d > eye.range)
		return true; // beyond the eye's reach: nothing to draw
	if (!seen(key.tile(), eye))
		return true; // off screen: nothing to draw (drawn, a coarse planet's worth of it went to the GPU each frame)
	// Within the near world's range as fine as at its edge: what it hasn't loaded
	// yet shows this, a column at a time (far/mask.h), and must be the ground's
	// own shape, not the coarse planet's cells.
	// high up, a tile's size on screen goes by how far it is through the air
	float seen = std::sqrt(d * d + eye.altitude * eye.altitude);
	// (once whole a tile stays whole a little longer: on the line, it flipped between two details)
	const Held::Entry *held = m_held.find(key);
	const float stay = held && held->whole == frame - 1 ? STAY_WHOLE : 1.0f;
	bool split = key.level > 0 && seen - eye.cut < (float)key.tile().span() * eye.split * stay;

	if (!split) {
		Held::Entry &e = m_held.entry(key);
		e.used = frame;
		if (e.ready) {
			e.whole = frame;
			draw.push_back(key);
			// near splitting: its children asked for ahead, after all that's needed
			if (eye.ahead && key.level > 0 && seen - eye.cut < (float)key.tile().span() * eye.split * AHEAD)
				for (s32 c = 0; c < 4; c++) {
					const Key child = key.child(c);
					if (!ready(child) && Choice::seen(child.tile(), eye))
						m_ahead.emplace_back(d / (float)child.tile().span(), child);
				}
			return true;
		}
		{
			const Tiling::Vec &m = m_places.of(key).middle;
			const double to[3] = { m.x - eye.at.x, m.y - eye.at.y, m.z - eye.at.z };
			const double len = std::max(1.0, std::hypot(to[0], to[1], to[2]));
			const double ahead = (to[0] * eye.heading.x + to[1] * eye.heading.y + to[2] * eye.heading.z) / len;
			// a limited stand-in (the game's): by blocks, nearest first, its stand-ins
			// put before it (order.h). Any stand-in (the Planetarium's, zooming): by its
			// own spans, coarse before fine everywhere, each level a step of the zoom
			const float away = d * (float)(1 - 0.6 * ahead);
			want.emplace_back(eye.stand_in > 0 ? away : away / (float)key.tile().span(), key);
		}
		// meanwhile, finer tiles from before, if all of them are there
		size_t mark = draw.size();
		// (standing in behind them, a coarser tile needn't have all of them:
		// what's there is kept, and it shows only through the rest)
		// (no deeper than FINER_DEPTH: kept looking past a missing one, with
		// keep_fine, a coarse planet not there yet was a search of every tile
		// under it to the finest, millions a frame; sprint 114)
		std::function<bool(const Key &, s32)> finer = [&](const Key &k, s32 depth) {
			if (k.level == 0 || depth == FINER_DEPTH)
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
		return false;
	}

	size_t mark = draw.size();
	bool all = true, there[4];
	for (s32 c = 0; c < 4; c++)
		all &= there[c] = choose(key.child(c), eye, want);
	if (all)
		return true;
	// a finer tile isn't there yet: this one stands in for all four
	Held::Entry *e = m_held.find(key);
	if (e && e->ready && eye.keep_fine) {
		// behind the finer ones that are there, so only the hole shows it: swapped
		// for them, a whole view flashed coarse for each new tile. Only its
		// quarters over the holes: the rest of it, at its own coarser heights,
		// showed past the finer land's edge, a block of it above or below the ground.
		// No coarser than fits() lets: near the eye a coarse cell's heights (a hill
		// top's, hundreds of blocks across) stood as a slab against the sky; there
		// the hole stays open, the near world's to fill
		e->used = frame;
		for (s32 c = 0; c < 4; c++) {
			if (there[c])
				continue;
			if (!fits(key.tile().span(), key.child(c), eye)) {
				m_holes++;
				continue;
			}
			m_behind.emplace_back(key, c);
			const Held::Entry::Range &r = e->ranges[c];
			m_unready += e->quarters[c].empty() && r.v1 > r.v0; // land there, nothing to draw it with: a gap
		}
		return true;
	}
	if (e && e->ready) {
		draw.resize(mark);
		draw.push_back(key);
		e->used = frame;
		return true;
	}
	return false;
}

bool Choice::fits(s32 span, const Key &hole, const Eye &eye) const
{
	// what the eye would draw there (choose splits a tile while nearer than
	// `split` of its spans past the cut), Eye::stand_in times over; and anything
	// no wider than half its distance: there a coarse cell's heights are a small
	// angle off, and far out, whatever's built stands in (no holes in the globe)
	const float d = distance(hole.tile(), eye);
	const float seen = std::sqrt(d * d + eye.altitude * eye.altitude);
	const float wanted = std::max((seen - eye.cut) / eye.split, (float)TILE);
	return eye.stand_in <= 0 || (float)span <= std::max(eye.stand_in * wanted, seen * FAR_STAND_IN);
}

} // namespace far
