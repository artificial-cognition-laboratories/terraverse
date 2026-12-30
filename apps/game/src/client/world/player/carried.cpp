// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/carried.h"

#include "src/client/render/items/held.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/game/arms/told.h"
#include <IMeshSceneNode.h>
#include <ISceneManager.h>
#include <SMesh.h>
#include <algorithm>
#include <cmath>
#include <quaternion.h>

using arms::works::Part;

namespace {
constexpr float SHOVE = 0.012f;   // nodes back for each m/s of recoil
constexpr float RISE = 1.1f;      // degrees up for each
constexpr float MOST_SHOVE = 5;   // m/s: past this it's as much as arms allow
constexpr float SPINS_DOWN = 2.5f; // a second: barrels let go

// z the other way over, as held::moving draws it
v3f over(v3f p) { return v3f(p.X, p.Y, -p.Z); }
v3f turnedOver(v3f degrees) { return v3f(-degrees.X, -degrees.Y, degrees.Z); }

// Where its cells are, in the whole's: their middle; for a bolt, its handle (what stands out to its right)
v3f grabOf(const moving::Piece &p);
// The middle of its farthest cells ahead
v3f muzzleOf(const moving::Piece &p);
float topOf(const voxels::Voxels &v);
} // namespace

Carried::Carried(Opts o) :
	m_frame(o.smgr.addEmptySceneNode(o.parent)),
	m_middle(o.whole.size()[0] / 2.f, o.whole.size()[1] / 2.f, o.whole.size()[2] / 2.f), m_per_metre(o.whole.perMetre()),
	m_draw_takes(o.works.draw), m_recoil(std::min(o.works.recoil, MOST_SHOVE)), m_zoom(o.works.zoom)
{
	const voxels::Handles &h = *o.whole.handles();
	const auto nodes = [&](v3f cell) { return over(cell - m_middle) / m_per_metre; };
	const v3f grip = nodes(h.grip);
	m_aim = {
		.carry = h.carry == voxels::Carry::LONG ? figure::Carry::LONG : figure::Carry::PISTOL,
		.grip = grip,
		.support = h.support ? std::optional<v3f>(nodes(*h.support)) : std::nullopt,
		.top = (h.sight.value_or(topOf(o.whole)) - m_middle.Y) / m_per_metre - grip.Y,
	};
	m_state.action = o.works.action;
	m_state.loads = o.works.loads;
	m_state.interval = o.works.interval;
	if (o.works.pieces.empty())
		draw({ .voxels = o.whole }, o.material, o.white, o.smgr);
	for (const moving::Piece &p : o.works.pieces)
		draw(p, o.material, o.white, o.smgr);
	const moving::Piece all{ .voxels = o.whole };
	m_muzzle = nodes(muzzleOf(o.works.pieces.empty() ? all : o.works.pieces.front())) * BS;
}

Carried::~Carried()
{
	m_frame->remove(); // its parts with it
}

void Carried::draw(const moving::Piece &piece, const std::function<void(scene::ISceneNode *)> &material, video::ITexture *white, scene::ISceneManager &smgr)
{
	const auto place = [&](v3f cell) { return over(cell - m_middle) * BS / m_per_metre; };
	const auto one = [&](const moving::Piece &p, std::optional<v3f> along) {
		scene::SMesh *mesh = held::moving(p, white);
		scene::IMeshSceneNode *node = smgr.addMeshSceneNode(mesh, m_frame);
		mesh->drop();
		material(node);
		node->forEachMaterial([&](video::SMaterial &mat) { mat.setTexture(0, white); });
		node->setPosition(place(p.about));
		m_drawn.push_back({ .part = p.part, .node = node, .at = place(p.about), .by = over(p.by) * BS / m_per_metre,
			.turn = turnedOver(p.turn), .grab = place(grabOf(piece)) / BS, .along = along });
	};
	m_has.insert(piece.part);
	if (piece.part != Part::STRING)
		return one(piece, std::nullopt);
	// a string: from each of its tips
	const auto &s = piece.voxels.size();
	const v3f size(s[0], s[1], s[2]), middle = piece.at + size / 2.f;
	const v3f reach = size.Y >= size.Z ? v3f(0, size.Y / 2, 0) : v3f(0, 0, size.Z / 2);
	for (const float side : { 1.f, -1.f }) {
		moving::Piece half = piece;
		half.about = middle + reach * side;
		one(half, over(reach * (-2 * side)) * BS / m_per_metre);
	}
}

void Carried::told(const arms::told::Told &t)
{
	using arms::told::Doing;
	m_state.loaded = t.loaded;
	switch (t.doing) {
	case Doing::FIRED:
		m_state.fired = 0;
		m_state.shots++;
		m_state.reloading.reset();
		m_state.drawn = 0;
		m_draws = 0;
		break;
	case Doing::LOADING:
		m_takes = std::max(t.seconds, 0.01f);
		m_state.reloading = 0;
		break;
	case Doing::DRAWING:
		m_draws = std::max(m_draw_takes, 0.01f);
		break;
	case Doing::STOPPED:
	case Doing::Count:
		m_state.reloading.reset();
		m_state.drawn = 0;
		m_draws = 0;
		break;
	}
}

figure::AimIn Carried::step(float dtime, float pitch, float sights)
{
	m_state.fired += dtime;
	if (m_state.reloading) // (held at its end till the server says it's done)
		m_state.reloading = std::min(*m_state.reloading + dtime / *m_takes, 1.f);
	if (m_draws > 0)
		m_state.drawn = std::min(m_state.drawn + dtime / m_draws, 1.f);
	if (m_has.count(Part::SPINNER)) {
		m_spin = m_state.fired < m_state.interval * 3 ? 1 / m_state.interval : m_spin * std::exp(-SPINS_DOWN * dtime);
		m_state.turns += m_spin * dtime;
	}
	v3f string;
	for (const Drawn &d : m_drawn) {
		const arms::works::Stroke s = arms::works::stroke(d.part, m_state);
		d.node->setVisible(s.shown);
		if (!d.along) {
			d.node->setPosition(d.at + d.by * s.by);
			d.node->setRotation(d.turn * s.turn);
			continue;
		}
		// from its tip to the hand: turned that way, and as long as that takes
		const v3f rest = *d.along / 2.f, to = rest + d.by * s.by;
		core::quaternion turn;
		turn.rotationFromTo(v3f(rest).normalize(), v3f(to).normalize());
		v3f euler;
		turn.toEuler(euler);
		d.node->setRotation(euler * core::RADTODEG);
		const float stretch = to.getLength() / (rest.getLength() * 2);
		d.node->setScale(std::fabs(rest.Y) > std::fabs(rest.Z) ? v3f(1, stretch, 1) : v3f(1, 1, stretch));
		string = d.by * s.by / BS;
	}
	figure::AimIn in = m_aim;
	in.pitch = pitch;
	in.sights = sights;
	const float shoved = arms::works::shoved(m_state) * m_recoil;
	// (a bow's pushed out as its string comes back: the hand on the string stays by the cheek)
	in.back = shoved * SHOVE - (m_state.action == arms::Action::DRAW ? string.getLength() : 0);
	in.rise = shoved * RISE;
	in.lowered = arms::works::lowered(m_state);
	if (const auto h = arms::works::hand(m_state, m_has))
		(h->side == arms::works::Hand::Side::RIGHT ? in.right : in.left) = onto(*h);
	return in;
}

std::optional<figure::HandTo> Carried::onto(const arms::works::Hand &h) const
{
	if (h.part == Part::BODY)
		return figure::HandTo{ .at = std::nullopt, .on = h.on }; // the pouch
	const auto d = std::find_if(m_drawn.begin(), m_drawn.end(), [&](const Drawn &x) { return x.part == h.part; });
	if (d == m_drawn.end())
		return std::nullopt;
	return figure::HandTo{ .at = d->grab + d->by * arms::works::stroke(h.part, m_state).by / BS, .on = h.on };
}

void Carried::place(const core::matrix4 &frame, v3f lift)
{
	m_frame->setPosition((frame.getTranslation() + lift) * BS);
	m_frame->setRotation(frame.getRotationDegrees());
}

void Carried::light(video::SColor colour)
{
	for (const Drawn &d : m_drawn)
		d.node->forEachMaterial([&](video::SMaterial &mat) { mat.ColorParam = colour; });
}

void Carried::show(bool on)
{
	m_frame->setVisible(on);
}

v3f Carried::muzzle() const
{
	v3f at = m_muzzle;
	m_frame->getAbsoluteTransformation().transformVect(at);
	return at;
}

namespace {

// The middle of its cells `among` says count
template <class Among>
v3f middleOf(const moving::Piece &p, Among among)
{
	const auto &s = p.voxels.size();
	v3f sum;
	int n = 0;
	for (int z = 0; z < s[2]; z++)
		for (int y = 0; y < s[1]; y++)
			for (int x = 0; x < s[0]; x++)
				if (p.voxels.at(x, y, z) && among(x, y, z)) {
					sum += v3f(x + 0.5f, y + 0.5f, z + 0.5f);
					n++;
				}
	return p.at + (n ? sum / (float)n : v3f(s[0] / 2.f, s[1] / 2.f, s[2] / 2.f));
}

v3f grabOf(const moving::Piece &p)
{
	const int right = p.voxels.size()[2] - 1;
	if (p.part == Part::BOLT)
		return middleOf(p, [&](int, int, int z) { return z == right; });
	return middleOf(p, [](int, int, int) { return true; });
}

v3f muzzleOf(const moving::Piece &p)
{
	const int end = p.voxels.size()[0] - 1;
	return middleOf(p, [&](int x, int, int) { return x == end; });
}

float topOf(const voxels::Voxels &v)
{
	const auto &s = v.size();
	for (int y = s[1] - 1; y >= 0; y--)
		for (int z = 0; z < s[2]; z++)
			for (int x = 0; x < s[0]; x++)
				if (v.at(x, y, z))
					return y + 1;
	return 0;
}

} // namespace
