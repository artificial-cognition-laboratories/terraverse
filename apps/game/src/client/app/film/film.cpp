// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/film.h"
#include "src/client/app/film/lens.h"
#include "src/client/views/game/camera.h"
#include "src/client/world/frame/clock.h"
#include "src/client/world/objects/clientobject.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/render/map/clientmap.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/threading/turns.h"
#include <IrrlichtDevice.h>
#include <IVideoDriver.h>
#include <ITimer.h>
#include <algorithm>
#include <cmath>
#include <sstream>

namespace film {

namespace {
constexpr float STILL = 4;        // s with nothing arriving before a shot's land is all there
constexpr float WARM_MOST = 240;  // s waited for it
constexpr u32 TRIES = 400;        // draws of a frame waiting on what it sees
constexpr u32 TITLE_TRIES = 600;  // draws waiting on the page
constexpr float RIDER = 6;        // nodes over the camera the unseen player's carried: over the grass and the water it looks at
constexpr u64 EACH = 3'600'000;   // ms: each shot begins on an hour of the clock, so it's the same whenever it's shot

Json::Value parsed(const std::string &json);
std::string written(const Json::Value &v);
}

Film::Film(Opts o) : o(std::move(o)) {}

Film::~Film()
{
	if (o.turns)
		o.turns->release();
}

float Film::tick(float dtime)
{
	hear();
	switch (m_state) {
	case State::Idle:
		return dtime;
	case State::Playing:
		to(m_t + dtime);
		if (m_t >= m_order.track.seconds)
			finish(false);
		else
			m_overlay->tell(m_t, ++m_page, o.camera, false);
		return dtime;
	case State::Warming:
		m_warm += dtime;
		m_still = m_quiet.step(o.client.getAtlas()) && o.turns->landSent() ? m_still + dtime : 0;
		if (m_still < STILL && m_warm < WARM_MOST)
			return dtime;
		if (m_still < STILL)
			warningstream << "film: " << m_order.id << " begins with its land still arriving after " << WARM_MOST << " s: " << arriving() << std::endl;
		rawstream << "film: " << m_order.id << " rolls, its land there after " << (int)m_warm << " s" << std::endl;
		// all there: from here time is the film's, and the server's told to begin the action
		m_base = std::max<u64>(++m_shots * EACH, o.client.clock().ms());
		o.client.clock().hold(m_base);
		o.turns->hold();
		o.client.sendUiEvent("camera.rolling", written(m_order.id));
		m_state = State::Rolling;
		return 0;
	case State::Rolling:
		turn(0);
		if (!m_action)
			return 0;
		m_state = State::Exposing;
		m_frame = m_sub = m_tries = 0;
		m_passing = !m_order.take->only.empty() && m_order.take->only.front() != 0;
		return to(0);
	case State::Exposing:
		return exposing();
	case State::Titling:
		return 0;
	}
	return dtime;
}

// The last picture kept, or its frame drawn again, or the next begun
float Film::exposing()
{
	if (m_passing)
		return nextFrame();
	const bool quiet = m_quiet.step(o.client.getAtlas()) && o.turns->landSent();
	if (!m_taken)
		return 0; // (nothing was drawn: the window's not up)
	if (!quiet && m_tries < TRIES) {
		m_tries++;
		m_taken.reset();
		turn(0); // (the server sends more land only as it steps)
		return 0;
	}
	if (!quiet && !m_late++)
		warningstream << "film: " << m_order.id << " kept a picture with its land on its way: " << arriving() << std::endl;
	m_tries = 0;
	m_exposure.add(std::move(*m_taken));
	m_taken.reset();
	if (++m_sub < m_order.take->sub)
		return to(at(m_frame, m_sub));
	m_sub = 0;
	Picture done = m_exposure.develop();
	const float t = at(m_frame, 0);
	if (!m_order.take->graphics || !m_overlay->any(t)) {
		keep(std::move(done));
		return nextFrame();
	}
	m_under = std::move(done);
	m_overlay->tell(t, ++m_page, o.camera, true);
	m_state = State::Titling;
	return 0;
}

std::string Film::arriving() const
{
	return o.turns->landSent() ? m_quiet.why() : "the server still sending, " + m_quiet.why();
}

float Film::nextFrame()
{
	const Take &take = *m_order.take;
	const u32 frames = (u32)std::lround(m_order.track.seconds * take.fps);
	m_frame++;
	if (m_frame >= frames || (!take.only.empty() && m_frame > take.only.back())) {
		finish(false);
		return 0;
	}
	m_passing = !take.only.empty() && !std::binary_search(take.only.begin(), take.only.end(), m_frame);
	const float moved = to(at(m_frame, 0));
	turn(1 / take.fps);
	return moved;
}

float Film::at(u32 frame, u32 sub) const
{
	const Take &take = *m_order.take;
	return (frame + sub * take.shutter / take.sub) / take.fps;
}

float Film::to(float t)
{
	const float by = std::max(0.f, t - m_t);
	m_t = t;
	if (filming()) {
		o.client.clock().hold(m_base + (u64)std::llround(t * 1000.0));
		// what the scene's own animations read
		if (!o.device.getTimer()->isStopped())
			o.device.getTimer()->stop();
		o.device.getTimer()->setTime((u32)o.client.clock().ms());
	}
	return by;
}

void Film::aim(float dtime)
{
	if (!on())
		return;
	// what it follows, as it's drawn now; gone, where it was
	if (m_order.places_body)
		if (const std::optional<v3f> p = body(m_order.places_body))
			m_places_from = m_places_trail->step(*p, dtime);
	if (m_order.looks_body)
		if (const std::optional<v3f> p = body(m_order.looks_body))
			m_looks_from = m_looks_trail->step(*p, dtime);
	camera::Pose pose = m_flown->at(m_t, m_places_from, m_looks_from);
	if (filming()) {
		if (m_state == State::Exposing && m_sub == 0 && m_tries == 0) {
			const v3s16 p = floatToInt(pose.at * BS, BS);
			if (o.client.ndef()->get(o.client.getEnv().getClientMap().getNode(p)).walkable)
				m_buried.push_back(m_t); // (told back: terra film says so)
		}
		if (m_order.take->sub > 1) {
			const v3f focused = m_looks_from + m_order.track.looks.front();
			pose = lens::through(pose, { .aperture = m_order.aperture,
					.focus = m_order.focus > 0 ? m_order.focus : (focused - pose.at).dotProduct(pose.look),
					.across = o.device.getVideoDriver()->getScreenSize().Width }, m_sub);
		}
		LocalPlayer &player = *o.client.getEnv().getLocalPlayer();
		player.setPosition((pose.at + v3f(0, RIDER, 0)) * BS);
		player.setSpeed(v3f(0));
		// (the server sends what they look at first, and the rest hardly at all)
		player.setYaw(std::atan2(-pose.look.X, pose.look.Z) * core::RADTODEG);
		player.setPitch(-std::asin(std::clamp(pose.look.Y, -1.f, 1.f)) * core::RADTODEG);
	}
	sky(m_t);
	o.camera.shoot(pose);
}

void Film::exposed(video::IVideoDriver *driver)
{
	if (m_state == State::Exposing && !m_passing)
		m_taken = readBack(driver);
	if (m_state != State::Titling)
		return;
	if (m_tries == 0)
		m_plate.lay(driver, m_under);
	m_plate.draw(driver);
}

void Film::shown(video::IVideoDriver *driver)
{
	if (m_state != State::Titling)
		return;
	Picture picture = readBack(driver);
	if (!Overlay::marked(picture, m_page)) {
		if (++m_tries > TITLE_TRIES)
			throw BaseException("film: the page never drew what's over " + m_order.id + " at " + std::to_string(m_t) + " s");
		return;
	}
	Overlay::unmark(picture, m_under);
	keep(std::move(picture));
	m_tries = 0;
	m_state = State::Exposing;
	m_passing = true; // (this frame's done: the next tick goes on)
}

void Film::keep(Picture picture)
{
	if (picture.size != core::dimension2du(m_order.take->width, m_order.take->height))
		throw BaseException("film: the window is " + std::to_string(picture.size.Width) + "x" + std::to_string(picture.size.Height) + ", not the size asked for");
	m_reel->write(picture);
}

// The player's own body, out of the picture or back in it
void Film::unseen(bool gone)
{
	LocalPlayer &player = *o.client.getEnv().getLocalPlayer();
	player.unseen = gone;
	if (GenericCAO *body = player.getCAO())
		body->updateMeshCulling();
}

void Film::skip()
{
	if (m_state == State::Playing)
		finish(true);
}

void Film::hear()
{
	for (auto &[key, json] : o.client.takeCamera()) {
		const Json::Value v = parsed(json);
		if (key == "camera") {
			if (v.isNull())
				finish(true);
			else
				begin(readOrder(v));
		} else if (key == "camera.action") {
			m_action = true;
		} else if (key == "camera.cue") {
			if (m_overlay)
				m_overlay->cue(v.asString(), m_t);
		} else if (key == "camera.step") {
			m_heard = v.asUInt();
		} else if (key == "camera.end" && o.filming) {
			o.end();
		}
	}
}

void Film::begin(Order order)
{
	if (on())
		finish(true);
	if (order.take && !(o.filming && o.turns)) {
		warningstream << "film: the server asked to film " << order.id << ", in a game that wasn't started to" << std::endl;
		return;
	}
	m_order = std::move(order);
	try {
		m_flown.emplace(m_order.track);
	} catch (const std::invalid_argument &e) {
		throw SerializationError(std::string("TOCLIENT_UI camera: ") + e.what());
	}
	m_places_trail.emplace(m_order.lag);
	m_looks_trail.emplace(m_order.lag);
	m_places_from = m_looks_from = v3f(0);
	m_t = m_warm = m_still = 0;
	m_action = m_passing = false;
	m_late = 0;
	m_buried.clear();
	m_overlay = std::make_unique<Overlay>(Overlay::Opts{ .over = m_order.over,
		.body = [this](u16 id) { return body(id); }, .clear = [this](const v3f &at) { return clear(at); }, .page = o.page });
	m_overlay->tell(-1, ++m_page, o.camera, false); // (the game's own HUD away)
	if (m_order.take) {
		unseen(true);
		m_reel = std::make_unique<Reel>(m_order.take->out);
		o.client.budget().lift(true);
		rawstream << "film: " << m_order.id << " waits on its land" << std::endl;
	}
	m_state = m_order.take ? State::Warming : State::Playing;
}

void Film::finish(bool skipped)
{
	if (!on())
		return;
	Json::Value v;
	v["id"] = m_order.id;
	v["skipped"] = skipped;
	v["late"] = m_late;
	v["buried"] = Json::arrayValue;
	for (const float t : m_buried)
		v["buried"].append(t);
	const bool filmed = filming();
	if (filmed)
		rawstream << "film: " << m_order.id << (skipped ? " stopped at " : " shot, ") << m_t << " s of it" << std::endl;
	m_state = State::Idle;
	m_reel.reset();
	m_overlay->leave();
	m_overlay.reset();
	o.camera.shoot(std::nullopt);
	if (filmed) {
		unseen(false);
		o.turns->release();
		o.client.clock().release();
		o.client.budget().lift(false);
		o.device.getTimer()->start();
	}
	o.client.sendUiEvent("camera.done", written(v));
}

void Film::turn(float dt)
{
	const std::optional<u32> step = o.turns->step(dt);
	if (!step)
		throw BaseException("film: the server stopped stepping");
	// it says each step on the wire once it's sent all that step did: heard, so is the rest
	const u64 until = porting::getTimeMs() + 5000;
	while (m_heard < *step) {
		o.client.hear();
		hear();
		if (m_heard >= *step)
			break;
		if (porting::getTimeMs() > until)
			throw BaseException("film: the server's step was never heard");
		porting::preciseSleepUs(100);
	}
}

std::optional<v3f> Film::body(u16 id) const
{
	ClientActiveObject *object = o.client.getEnv().getActiveObject(id);
	return object ? std::optional(object->getPosition() / BS) : std::nullopt;
}

bool Film::clear(const v3f &at) const
{
	const v3f eye = o.camera.getPosition() / BS;
	const v3f way = at - eye;
	const float far = way.getLength();
	ClientMap &map = o.client.getEnv().getClientMap();
	for (float d = 0.5f; d < far - 0.6f; d += 0.25f)
		if (o.client.ndef()->get(map.getNode(floatToInt((eye + way * (d / far)) * BS, BS))).walkable)
			return false;
	return true;
}

void Film::sky(float t)
{
	if (!m_order.days)
		return;
	const float share = std::clamp(t / m_order.track.seconds, 0.f, 1.f);
	const double day = (*m_order.days)[0] + ((*m_order.days)[1] - (*m_order.days)[0]) * share;
	ClientEnvironment &env = o.client.getEnv();
	env.setDayCount((u32)std::floor(day));
	env.setTimeOfDay((u32)std::lround((day - std::floor(day)) * 24000) % 24000);
}

namespace {

Json::Value parsed(const std::string &json)
{
	Json::Value v;
	std::string errors;
	std::istringstream in(json);
	if (!Json::parseFromStream(Json::CharReaderBuilder(), in, &v, &errors))
		throw SerializationError("TOCLIENT_UI camera isn't JSON: " + errors);
	return v;
}

std::string written(const Json::Value &v)
{
	Json::StreamWriterBuilder b;
	b["indentation"] = "";
	return Json::writeString(b, v);
}

} // namespace

} // namespace film
