// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/view.h"
#include "src/client/app/shell/lab/common/figure.h"
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace lab::faunagen {

namespace {
constexpr float BLOW = 0.75f; // s: a blow, as the game's creatures strike

constexpr float FOV = 0.7f;
const video::SColor NIGHT(255, 7, 11, 17); // theme.css --night-0, as the wiki's scenes
const video::SColor TILE_A(255, 52, 62, 50), TILE_B(255, 44, 53, 43), RISER(255, 36, 42, 36);
constexpr float FAR = 200;   // m from the start it may walk before it's set back there
constexpr float ARRIVE = 0.15f;   // m: there
constexpr float SLOWING = 0.6f;   // m: it slows over the last of its way
constexpr float TURN_RATE = 1.6f; // rad/s, the most it turns toward where it was sent
constexpr float PICK_STEP = 0.05f, PICK_FAR = 120; // m: a click's ray, marched
const video::SColor MARK(255, 110, 160, 200);
constexpr float FOLLOW = 6;  // 1/s: how fast the camera's height catches it up

video::SColor colourOf(uint32_t rgb);

} // namespace

View::View(Opts opts) :
	m_opts(opts),
	// a turned one from its right as it starts, staying put as it walks (a click sends it somewhere to be seen
	// going); a held one side on, turning with it
	m_orbit(opts.camera == Camera::Held ? Orbit::Opts{ /* yaw */ 1.5708f, /* pitch */ 0.18f, /* lowest */ 0.18f, /* fov */ FOV }
										: Orbit::Opts{ /* yaw */ 0.9f, /* pitch */ 0.3f, /* lowest */ -0.1f, /* fov */ FOV })
{}

void View::show(uint64_t hash, const Specimen &specimen)
{
	if (m_hash == hash)
		return;
	m_hash = hash;
	const fauna::Creature c = specimen::creature(specimen);
	m_coat = c.coat;
	// (they hold the rig)
	m_walker.reset();
	m_flyer.reset();
	m_flight.reset();
	m_rig = std::make_unique<fauna::Rig>(fauna::rig(c));
	m_walker = std::make_unique<fauna::Walker>(fauna::Walker::Opts{ /* rig */ *m_rig });
	if (!m_rig->wings.empty()) {
		m_flyer = std::make_unique<fauna::Flyer>(fauna::Flyer::Opts{ /* rig */ *m_rig });
		m_flight = std::make_unique<Flight>(Flight::Opts{ /* rig */ *m_rig });
	}
	model();
	// framed to its length and height, from its rump to its nose
	const float length = (m_rig->chest - m_rig->rump).getLength() + m_rig->neck_rest.getLength() + m_rig->bones[m_rig->skull].length +
			m_rig->bones[m_rig->snout].length;
	m_fit = std::max(length * 1.2f, m_rig->height * 2.0f) * 0.5f / std::tan(FOV / 2) * 1.1f;
}

void View::look(Look look)
{
	if (look == m_look)
		return;
	m_look = look;
	model();
}

void View::model()
{
	const float grain = LOOKS[(size_t)m_look].grain;
	m_model = m_rig && grain > 0 ? std::make_unique<fauna::Model>(fauna::Model::Opts{ /* rig */ *m_rig, /* coat */ m_coat, /* grain */ grain })
								 : nullptr;
}

void View::step(float dt, const Walk &walk)
{
	if (!m_walker)
		return;
	const GroundRow &ground = GROUNDS[(size_t)walk.ground];
	if (&ground != m_ground || m_at.getLength() > FAR) {
		m_ground = &ground;
		m_at = v3f(0, 0, 0);
		m_heading = 0;
		m_laid.reset();
		m_to.reset();
		m_arrived = false;
		m_walker->reset();
		if (m_flight) // (back on its feet at the start)
			m_flight = std::make_unique<Flight>(Flight::Opts{ /* rig */ *m_rig });
	}
	const fauna::Pose &pose = flying() ? flown(dt, ground) : walked(dt, walk, ground);

	shell::Quads::Mesh body;
	body.version = ++m_versions;
	for (const fauna::Quad &q : m_model ? m_model->quads(pose) : fauna::body(*m_rig, pose, m_coat)) {
		shell::Quads::Quad out;
		for (int i = 0; i < 4; i++) {
			out.corner[i] = q.corners[i];
			out.colour[i] = colourOf(q.colour[i]);
		}
		out.normal = q.normal;
		body.quads.push_back(out);
	}
	m_body.set(std::move(body));

	// a figure for scale, walking beside it on its far side (the camera starts on its right)
	const v3f right(std::cos(m_heading), 0, -std::sin(m_heading));
	const float wide = m_rig->bones[m_rig->torso.back()].from.half_wide;
	v3f foot = m_at - right * (wide + 0.9f);
	foot.Y = ground.height(foot.X, foot.Z);
	shell::Quads::Mesh scale;
	scale.version = m_versions;
	figure::person(scale.quads, foot);
	m_figure.set(std::move(scale));

	lay(ground);
	marker(ground);
	// kept on it along the ground (a gallop would leave a lagging camera behind), eased up and down steps
	// (and held on it in the air: it climbs faster than an eased camera follows)
	if (flying()) {
		m_target = v3f(m_at.X, m_air, m_at.Z);
	} else {
		const float y = m_rig->hip * 0.9f + ground.height(m_at.X, m_at.Z);
		m_target = v3f(m_at.X, m_target.Y + (y - m_target.Y) * std::min(1.0f, dt * FOLLOW), m_at.Z);
	}
}

void View::draw(video::IVideoDriver *driver)
{
	if (m_rect.getArea() <= 0 || !m_walker)
		return;
	const core::dimension2du window = driver->getScreenSize();
	driver->draw2DRectangle(NIGHT, m_rect);
	driver->setViewPort(m_rect);
	driver->clearBuffers(video::ECBF_DEPTH);
	const float aspect = (float)m_rect.getWidth() / std::max(1, m_rect.getHeight());
	m_orbit.look(driver, m_target, m_fit, aspect, turn());
	m_land.draw(driver);
	m_figure.draw(driver);
	m_marker.draw(driver);
	m_body.draw(driver);
	driver->setViewPort(core::recti(0, 0, window.Width, window.Height));
}

bool View::handle(const SEvent &event)
{
	if (m_opts.camera != Camera::Turned || !m_orbit.handle(event, m_rect))
		return false;
	if (const std::optional<v2s32> click = m_orbit.clicked())
		pick(*click);
	return true;
}

const fauna::Pose &View::walked(float dt, const Walk &walk, const GroundRow &ground)
{
	float speed = std::clamp(walk.speed, 0.0f, fauna::gait::top(*m_rig));
	if (const std::optional<Going> g = going(dt, speed)) {
		speed = g->speed;
		m_heading = g->heading;
	} else if (m_to || m_arrived) {
		speed = 0;
	} else {
		m_heading += walk.turn * dt;
	}
	const v3f ahead(std::sin(m_heading), 0, std::cos(m_heading));
	m_at += ahead * (speed * dt);
	float strike = 0;
	if (m_blow >= 0) {
		m_blow += dt;
		strike = m_blow < BLOW ? std::max(m_blow / BLOW, 1e-3f) : 0;
		if (m_blow >= BLOW)
			m_blow = -1;
	}
	return m_walker->step({ dt, m_at, m_heading, ahead * speed, ground.height, strike });
}

const fauna::Pose &View::flown(float dt, const GroundRow &ground)
{
	const Flight::Now now = m_flight->step(dt, ground.height);
	m_at = v3f(now.at.X, 0, now.at.Z);
	m_heading = now.heading;
	m_air = now.at.Y;
	const fauna::Pose &pose = m_flyer->step({ dt, now.at, now.heading, now.velocity, ground.height });
	if (now.landed) {
		// on its feet where it came down, standing
		m_to.reset();
		m_arrived = true;
		m_walker->reset();
		m_flyer->reset();
	}
	return pose;
}

void View::fly()
{
	if (!m_flight)
		throw std::invalid_argument("only a bird flies");
	if (m_flight->flying()) {
		m_to = m_flight->below();
		m_flight->down(*m_to);
		return;
	}
	m_to.reset();
	m_arrived = false;
	m_flight->up(v3f(m_at.X, m_ground ? m_ground->height(m_at.X, m_at.Z) : 0, m_at.Z) + v3f(0, m_rig->legs.front().joint.Y, 0), m_heading);
}

// Steering for where it was sent: turning toward it no faster than TURN_RATE, slowing to turn sharply and to arrive
std::optional<View::Going> View::going(float dt, float speed)
{
	if (!m_to)
		return std::nullopt;
	const v3f off = *m_to - m_at;
	const float distance = std::hypot(off.X, off.Z);
	if (distance < ARRIVE) {
		m_to.reset();
		m_arrived = true;
		return std::nullopt;
	}
	const float want = std::atan2(off.X, off.Z);
	const float turn = std::remainder(want - m_heading, 6.2831853f);
	const float most = TURN_RATE * dt;
	const float heading = m_heading + std::clamp(turn, -most, most);
	const float slow = std::clamp(std::cos(turn), 0.25f, 1.0f) * std::clamp(distance / SLOWING, 0.3f, 1.0f);
	return Going{ speed * slow, heading };
}

// Where a click lands on the ground: marched along its ray till it's under the ground, then halved down to the
// crossing
void View::pick(v2s32 pixel)
{
	if (!m_ground || !m_rig)
		return;
	const Orbit::Ray ray = m_orbit.ray(pixel, m_rect, m_target, m_fit, turn());
	const auto under = [&](float t) {
		const v3f p = ray.from + ray.way * t;
		return p.Y < m_ground->height(p.X, p.Z);
	};
	float last = 0;
	for (float t = PICK_STEP; t < PICK_FAR; t += PICK_STEP) {
		if (!under(t)) {
			last = t;
			continue;
		}
		float lo = last, hi = t;
		for (int i = 0; i < 20; i++)
			(under((lo + hi) / 2) ? hi : lo) = (lo + hi) / 2;
		const v3f p = ray.from + ray.way * hi;
		m_to = v3f(p.X, 0, p.Z);
		m_arrived = false;
		if (flying())
			m_flight->down(*m_to); // (it lands there)
		return;
	}
}

// A mark on the ground where it was sent: a small cross, gone once it's there
void View::marker(const GroundRow &ground)
{
	shell::Quads::Mesh mark;
	mark.version = m_to ? m_versions : 0;
	if (m_to) {
		const v3f at(m_to->X, ground.height(m_to->X, m_to->Z) + 0.02f, m_to->Z);
		const float r = std::max(0.12f, m_rig->hip * 0.15f), w = r * 0.25f;
		figure::box(mark.quads, at + v3f(-r, 0, -w), at + v3f(r, 0.02f, w), MARK);
		figure::box(mark.quads, at + v3f(-w, 0, -r), at + v3f(w, 0.02f, r), MARK);
	}
	m_marker.set(std::move(mark));
}

std::optional<fauna::Walker::Readout> View::readout() const
{
	if (!m_walker || flying())
		return std::nullopt;
	return m_walker->readout();
}

std::optional<fauna::Flyer::Readout> View::flight() const
{
	if (!flying())
		return std::nullopt;
	return m_flyer->readout();
}

// The ground round where it's got to, in tiles a third of its hip's height (a quarter metre at least): laid again
// only when it's crossed into another tile
void View::lay(const GroundRow &ground)
{
	const float tile = std::max(0.25f, m_rig->hip / 3);
	const v3f snapped(std::floor(m_at.X / tile) * tile, 0, std::floor(m_at.Z / tile) * tile);
	if (m_laid && *m_laid == snapped)
		return;
	m_laid = snapped;
	const int reach = (int)std::ceil((m_fit * 1.6f + 2) / tile);
	shell::Quads::Mesh land;
	land.version = ++m_versions;
	for (int i = -reach; i < reach; i++)
		for (int k = -reach; k < reach; k++) {
			const float x0 = snapped.X + i * tile, z0 = snapped.Z + k * tile, x1 = x0 + tile, z1 = z0 + tile;
			const long cx = std::lround(x0 / tile), cz = std::lround(z0 / tile);
			const video::SColor c = ((cx + cz) & 1) ? TILE_A : TILE_B;
			shell::Quads::Quad q;
			if (ground.stepped) {
				const float y = ground.height((x0 + x1) / 2, (z0 + z1) / 2);
				q.corner[0] = v3f(x0, y, z0);
				q.corner[1] = v3f(x0, y, z1);
				q.corner[2] = v3f(x1, y, z1);
				q.corner[3] = v3f(x1, y, z0);
				// (every quad wound so (c1 − c0) × (c2 − c0) points the way it faces: the side shell::Quads draws)
			// a riser where the next tile ahead stands higher or lower
				const float next = ground.height((x0 + x1) / 2, z1 + tile / 2);
				if (next != y) {
					shell::Quads::Quad r;
					const float lo = std::min(y, next), hi = std::max(y, next);
					r.corner[0] = v3f(x0, lo, z1);
					r.corner[1] = v3f(x0, hi, z1);
					r.corner[2] = v3f(x1, hi, z1);
					r.corner[3] = v3f(x1, lo, z1);
					r.normal = v3f(0, 0, next > y ? -1.0f : 1.0f);
					if (next < y) // (wound so its cross product points to the lower side, which it faces)
						std::swap(r.corner[1], r.corner[3]);
					for (video::SColor &each : r.colour)
						each = RISER;
					land.quads.push_back(r);
				}
			} else {
				q.corner[0] = v3f(x0, ground.height(x0, z0), z0);
				q.corner[1] = v3f(x0, ground.height(x0, z1), z1);
				q.corner[2] = v3f(x1, ground.height(x1, z1), z1);
				q.corner[3] = v3f(x1, ground.height(x1, z0), z0);
			}
			v3f n = (q.corner[2] - q.corner[0]).crossProduct(q.corner[3] - q.corner[1]);
			n.normalize();
			q.normal = n.Y < 0 ? -n : n;
			for (video::SColor &each : q.colour)
				each = c;
			land.quads.push_back(q);
		}
	m_land.set(std::move(land));
}

namespace {

video::SColor colourOf(uint32_t rgb)
{
	return video::SColor(255, (rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
}

} // namespace

} // namespace lab::faunagen
