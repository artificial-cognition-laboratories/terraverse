// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/scenes/kinds/planetarium.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/client/views/planetarium/framing.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/log.h"
#include "src/client/app/shell/bridge/bridge.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/shell/bridge/loading.h"
#include "library/universe/worlds/gen/terra/terragen/terragen.h"
#include "library/universe/space/system/system.h"
#include "src/engine/platform/util/text/base64.h"
#include <IEventReceiver.h>
#include <IVideoDriver.h>
#include <cmath>
#include <cstdio>
#include <map>

namespace shell {

// The lean (screen halves): the camera orbits the planet, which holds its
// place on screen and turns in it; the star and sky, at infinity, pass behind
// round its axis; less over and under it, which is the more disorienting
constexpr float LEAN_ACROSS = 0.035f * 0.75f * 0.25f, LEAN_UP = 0.035f * 0.5f * 0.25f; // a quarter of what it was: felt, not seen
constexpr double LEAN_EASE = 1.2;          // seconds to most of the way: slow, never a snap
constexpr double TURN_SECONDS = 8 * 60;    // one of the planet's days, on the menu
constexpr double WANDER = 0.35;            // of the lean, with the mouse still
constexpr double WARM_MS = 3;              // a frame's share of uploading the next body's land
constexpr std::chrono::seconds TRIM_AFTER{ 60 }; // closed this long, a parked body lets its finer land go

using planetarium::MarkerLayer;
using View = planetarium::Planetarium;

static const char *const VERBS[] = { "planetarium.show", "planetarium.hide", "planetarium.focus", "planetarium.markers",
	"planetarium.viewport", "planetarium.fly", "planetarium.frame", "planetarium.layer", "planetarium.time", "planetarium.seams", "planetarium.scene", "planetarium.orbits" };

// a finite number field, or none if it's absent; BadIntent if it's anything else
static std::optional<double> number(const Json::Value &v, const char *name)
{
	if (!v.isMember(name))
		return std::nullopt;
	const Json::Value &f = v[name];
	if (!f.isNumeric() || !std::isfinite(f.asDouble()))
		err::fail(shell::errors::BadIntent, { .detail = std::string("planetarium: '") + name + "' must be a number" });
	return f.asDouble();
}

static double needed(const Json::Value &v, const char *name)
{
	const std::optional<double> n = number(v, name);
	if (!n)
		err::fail(shell::errors::BadIntent, { .detail = std::string("planetarium: needs '") + name + "'" });
	return *n;
}

static std::vector<MarkerLayer::Marker> markersOf(const Json::Value &list)
{
	if (!list.isArray())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium: markers must be a list" });
	std::vector<MarkerLayer::Marker> out;
	for (const Json::Value &m : list) {
		if (!m.isObject() || !m["colour"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium: a marker is { latitude, longitude, colour: \"#rrggbb\" }" });
		unsigned r, g, b;
		const std::string colour = m["colour"].asString();
		if (colour.size() != 7 || std::sscanf(colour.c_str(), "#%2x%2x%2x", &r, &g, &b) != 3)
			err::fail(shell::errors::BadIntent, { .detail = "planetarium: a marker's colour is \"#rrggbb\", not '" + colour + "'" });
		out.push_back({ needed(m, "latitude"), needed(m, "longitude"), video::SColor(255, r, g, b),
				m.isMember("altitude") ? needed(m, "altitude") : 0.0 });
	}
	return out;
}

Planetarium::Planetarium(Opts opts) : m_opts(std::move(opts))
{
	m_opts.shell.on("planetarium.show", [this](const Json::Value &intent) { return show(intent); });
	m_opts.shell.on("planetarium.hide", [this](const Json::Value &) {
		hide();
		return Json::Value();
	});
	m_opts.shell.on("planetarium.focus", [this](const Json::Value &intent) { return focus(intent); });
	m_opts.shell.on("planetarium.markers", [this](const Json::Value &intent) { return markers(intent); });
	m_opts.shell.on("planetarium.viewport", [this](const Json::Value &intent) { return viewport(intent); });
	m_opts.shell.on("planetarium.fly", [this](const Json::Value &intent) { return fly(intent); });
	m_opts.shell.on("planetarium.frame", [this](const Json::Value &intent) { return frame(intent); });
	m_opts.shell.on("planetarium.layer", [this](const Json::Value &intent) { return layer(intent); });
	m_opts.shell.on("planetarium.time", [this](const Json::Value &intent) { return time(intent); });
	m_opts.shell.on("planetarium.seams", [this](const Json::Value &intent) { return seams(intent); });
	m_opts.shell.on("planetarium.orbits", [this](const Json::Value &intent) {
		if (!intent.isObject() || !intent["shown"].isBool())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.orbits takes { shown }" });
		m_orbits = intent["shown"].asBool();
		return Json::Value();
	});
	m_opts.shell.on("planetarium.scene", [this](const Json::Value &intent) { return scene(intent); });
}

Planetarium::~Planetarium()
{
	for (const char *verb : VERBS)
		m_opts.shell.off(verb);
}

void Planetarium::serve(Body body, std::optional<Json::Value> backdrop)
{
	if (m_holding) {
		// what's held stays till it's let go (release): the new server's from then
		m_body = std::move(body);
		m_backdrop = std::move(backdrop);
		return;
	}
	clear();
	m_body = std::move(body);
	m_backdrop = std::move(backdrop);
	if (m_backdrop)
		ask(*m_backdrop);
}

void Planetarium::hold()
{
	if (m_making.valid())
		m_making.wait(); // its work may use what the last server owns
	m_making = {};
	m_wanted.reset();
	m_makingWanted = false;
	m_afterMade.clear();
	m_body = nullptr;
	m_backdrop.reset();
	m_holding = true;
}

void Planetarium::release()
{
	if (!m_holding)
		return;
	m_holding = false;
	Body body = std::move(m_body);
	std::optional<Json::Value> backdrop = std::move(m_backdrop);
	clear();
	m_body = std::move(body);
	m_backdrop = std::move(backdrop);
	if (m_backdrop)
		ask(*m_backdrop);
}

void Planetarium::clear()
{
	if (std::shared_ptr<const void> galaxy = planetarium::Galaxy::held())
		m_galaxy = std::move(galaxy);
	if (m_making.valid())
		m_making.wait(); // its work may use what the last server owns
	m_making = {};
	m_wanted.reset();
	m_makingWanted = false;
	m_afterMade.clear();
	m_body = nullptr;
	m_backdrop.reset();
	m_scene = Scene{};
	m_held = false;
	m_orbits = true; // (whoever's served next: the game has its own view)
	hide();
	m_markers.clear();
	m_view.reset();
	m_insets = Insets{};
	m_parked.reset(); // the last window's bodies
	m_looked = false;
}

void Planetarium::ask(const Json::Value &body)
{
	if (!m_body)
		err::fail(shell::errors::NotAPlanet);
	if (shown() && body == m_asked)
		return; // that one's on screen (or coming): kept, not made again
	m_wanted = m_body(body);
	m_makingWanted = false; // whatever's on the worker now is out of date
	m_asked = body;
	// (a world code's steps are recorded from the moment it's asked for; a
	// body asked for otherwise, once it's laid out: show())
	if (body.isObject() && body["code"].isString()) {
		m_makingCode = body["code"].asString();
		m_makingSince = terragen::clock();
	}
	start();
}

void Planetarium::start()
{
	if (m_making.valid() || !m_wanted)
		return;
	m_making = std::async(std::launch::async, *m_wanted);
	m_makingWanted = true;
}

void Planetarium::collect()
{
	if (!m_making.valid() || m_making.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
		return;
	const bool wanted = m_makingWanted;
	m_makingWanted = false;
	try {
		planetarium::Planetarium::Opts made = m_making.get();
		if (!wanted) {
			start(); // overtaken: the latest instead
			return;
		}
		m_wanted.reset();
		show(std::move(made));
	} catch (const err::Error &e) {
		if (!wanted) {
			start();
			return;
		}
		// asked for from the page, which has moved on: the view stays as it is
		infostream << "shell: planetarium.show refused: " << e.what() << std::endl;
		m_wanted.reset();
		m_afterMade.clear();
		m_asked = Json::Value();
		return;
	}
	std::vector<std::function<void()>> after = std::move(m_afterMade);
	m_afterMade.clear();
	for (const auto &ask : after) {
		try {
			ask();
		} catch (const err::Error &e) {
			infostream << "shell: planetarium: " << e.what() << std::endl;
		}
	}
}

void Planetarium::show(View::Opts body)
{
	TF_ZONE("Planetarium: a body shown");
	if (m_parked && !shown() && m_parked->body() == body.body && m_parked->code() == body.horizon.code && m_parked->tuned() == body.horizon.tuned()) {
		// the one hidden last (or prepared): back as it was, its land already built
		m_current = std::move(m_parked);
		m_parkedAt.reset();
		m_current->markers(m_markers);
		m_current->layer(m_layer);
		apply(*m_current);
		return;
	}
	if (body.horizon.code != m_makingCode) {
		m_makingCode = body.horizon.code;
		m_makingSince = terragen::clock();
	}
	body.driver = m_opts.driver;
	auto next = std::make_unique<View>(std::move(body));
	if (const View *was = m_current ? m_current.get() : m_next.get())
		next->keep(*was); // the same view of the new body
	next->markers(m_markers);
	next->layer(m_layer);
	apply(*next);
	if (m_scene.shot && !m_held)
		compose(*next); // (the backdrop made again, under it; a held camera's kept by keep())
	m_next = std::move(next);
}

void Planetarium::apply(View &p) const
{
	p.seams(m_seams);
	p.look(m_look);
	p.orbits(m_orbits && !m_scene.shot);
	p.day(m_clock.date * p.system().year());
}

void Planetarium::tick(double seconds)
{
	collect();
	m_scene.t += seconds;
	const double step = seconds / m_scene.seconds;
	m_scene.home = std::clamp(m_scene.home + (m_scene.shot == Shot::Home ? step : -step), 0.0, 1.0);
	// the room the page leaves changes at once (a panel comes or goes, mid-move
	// often): the planet follows it eased, never a jump
	m_roomNow += (room() - m_roomNow) * (f32)(1 - std::exp(-seconds / ROOM_EASE));
	if (m_clock.running) {
		m_clock.date += seconds * m_clock.rate;
		m_clock.date -= std::floor(m_clock.date); // round the year again
	} else if (m_scene.shot && m_current) {
		// the composed picture's planet turns (unreported: the page's clock is stopped)
		m_clock.date += seconds / (TURN_SECONDS * m_current->system().year());
		m_clock.date -= std::floor(m_clock.date);
	}
	// after the mouse, eased; still a while, a slow wander of its own
	m_lean.since += seconds;
	const double t = m_lean.since, wander = WANDER * std::clamp((t - 4) / 6, 0.0, 1.0);
	const v2f aim = m_lean.want * (f32)(1 - wander) + v2f((f32)std::sin(t * 0.11), (f32)std::sin(t * 0.07 + 1)) * (f32)wander;
	m_lean.now += (aim - m_lean.now) * (f32)(1 - std::exp(-seconds * 3 / LEAN_EASE));
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			apply(*p);
	// the page's date follows, a few times a second while it runs
	m_clock.reported += seconds;
	if (m_clock.running && m_clock.reported > 0.25) {
		m_clock.reported = 0;
		Json::Value message;
		message["kind"] = "planetarium";
		message["event"] = "time";
		message["date"] = m_clock.date;
		message["running"] = true;
		m_opts.shell.send(message);
	}
}

// The page is told how far a body asked for is from replacing the one shown,
// by stage (shell/loading.h): at once when a stage starts or ends, else at most
// ten times a second; and once when it's there (null)
void Planetarium::tellMaking()
{
	const bool making = m_wanted.has_value() || (m_making.valid() && m_makingWanted) || m_next != nullptr;
	Json::Value loading;
	if (making && !m_makingCode.empty())
		loading = loadingOf(m_makingCode, m_makingSince);
	else if (making) {
		// (a body laid out before its code's known)
		loading["share"] = 0;
		loading["stages"] = Json::Value(Json::arrayValue);
	}
	if (loading == m_told)
		return;
	const auto states = [](const Json::Value &l) {
		std::string out;
		for (const Json::Value &stage : l["stages"])
			out += stage["state"].asString() + ",";
		return out;
	};
	const double now = terragen::clock();
	if (!loading.isNull() && !m_told.isNull() && states(loading) == states(m_told) && now - m_toldAt < 0.1)
		return;
	m_told = loading;
	m_toldAt = now;
	Json::Value message;
	message["kind"] = "planetarium";
	message["event"] = "making";
	message["loading"] = loading;
	m_opts.shell.send(message);
}

Json::Value Planetarium::time(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.time takes { running?, date? } (date: 0..1 of the year)" });
	if (intent.isMember("running")) {
		if (!intent["running"].isBool())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.time: 'running' is true or false" });
		m_clock.running = intent["running"].asBool();
	}
	if (const std::optional<double> date = number(intent, "date")) {
		if (*date < 0 || *date > 1)
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.time: 'date' is 0 to 1, through the year" });
		m_clock.date = *date;
	}
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			apply(*p);
	return Json::Value();
}

planetarium::Shot Planetarium::leaned() const
{
	planetarium::Shot s = planetarium::HOME_SHOT;
	const float k = (float)(m_scene.home * m_scene.home * (3 - 2 * m_scene.home)); // none while easing out
	s.star -= v2f(m_lean.now.X * LEAN_ACROSS, m_lean.now.Y * LEAN_UP) * k;
	return s;
}

void Planetarium::pointer(v2s32 at)
{
	const v2f was = m_lean.want;
	m_lean.want = v2f(std::clamp(2.f * at.X / std::max(1u, m_screen.X) - 1, -1.f, 1.f),
			std::clamp(1 - 2.f * at.Y / std::max(1u, m_screen.Y), -1.f, 1.f));
	if (m_lean.want != was)
		m_lean.since = 0; // moved: the mouse leads, the wander waits
}

v2f Planetarium::room() const
{
	const float k = m_opts.shell.scale();
	return v2f((f32)((m_insets.left - m_insets.right) * k / std::max(1u, m_screen.X)),
			(f32)(-(m_insets.top - m_insets.bottom) * k / std::max(1u, m_screen.Y)));
}

planetarium::Framing Planetarium::framingFor(Shot shot) const
{
	if (shot == Shot::Home)
		return planetarium::framing::of(leaned(), (float)m_screen.X, (float)m_screen.Y);
	// the home shot's star way across the screen and its side of the body, so
	// from there it's a swing round toward the day side; framed in what the page leaves
	const planetarium::Framing home = planetarium::framing::of(planetarium::HOME_SHOT, (float)m_screen.X, (float)m_screen.Y);
	return planetarium::Framing{ planetarium::PLAY_ALTITUDE, v2f(), planetarium::PLAY_OFF, home.roll, home.around, 1.f };
}

void Planetarium::compose(View &p)
{
	if (!m_scene.shot)
		throw BaseException("shell::Planetarium: composed with no shot");
	const planetarium::Framing to = framingFor(*m_scene.shot);
	planetarium::Framing f = to;
	if (m_scene.from) {
		// each number eased: a turn and a swing round the body, never a twist
		const double x = std::clamp(m_scene.t / m_scene.seconds, 0.0, 1.0), e = x * x * x * (x * (6 * x - 15) + 10);
		const planetarium::Framing &a = *m_scene.from;
		const auto mix = [e](double p, double q) { return p + (q - p) * e; };
		const double roll = a.roll + std::remainder(to.roll - a.roll, 2 * M_PI); // the short way round
		f = planetarium::Framing{ mix(a.altitude, to.altitude), a.centre + (to.centre - a.centre) * (f32)e, mix(a.off, to.off),
			mix(a.roll, roll), mix(a.around, to.around), (f32)mix(a.sky, to.sky) };
	}
	m_scene.now = f;
	// in the room the page leaves, as it's eased to (tick)
	p.aim(f.centre + m_roomNow);
	p.skyLevel(f.sky);
	p.compose(f, 0);
}

void Planetarium::opening()
{
	m_scene = Scene{ Shot::Home, std::nullopt, std::nullopt, 0, 1, 1 };
	m_roomNow = room();
	m_clock.date = planetarium::HOME_SHOT.date;
	m_clock.running = false;
	for (View *p : { m_current.get(), m_next.get() })
		if (p) {
			apply(*p);
			compose(*p);
		}
}

Json::Value Planetarium::scene(const Json::Value &intent)
{
	static const std::map<std::string, Shot> SHOTS{ { "home", Shot::Home }, { "play", Shot::Play } };
	if (!intent.isObject() || !(intent["shot"].isNull() || intent["shot"].isString()))
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.scene takes { shot: \"home\" | \"play\" | null, seconds }" });
	const double seconds = needed(intent, "seconds");
	if (seconds <= 0 || seconds > 60)
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.scene: it takes up to 60 seconds" });
	std::optional<Shot> shot;
	if (intent["shot"].isString()) {
		const auto found = SHOTS.find(intent["shot"].asString());
		if (found == SHOTS.end())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.scene: no shot '" + intent["shot"].asString() + "'" });
		shot = found->second;
	}
	if (shot == m_scene.shot)
		return Json::Value(); // there already (the menu opened on it)
	if (shot == Shot::Home && !m_scene.shot) {
		m_clock.date = planetarium::HOME_SHOT.date; // (from a page's own view: the home shot's moment)
		m_clock.running = false;
	}
	// from wherever it's framed now, mid-move or not, or where the mouse left it
	if (m_held && m_current) {
		m_scene.now = m_current->framed();
		// the centre as compose takes it: the page's room is its own
		m_scene.now->centre -= m_roomNow;
	}
	m_held = false;
	m_scene.from = m_scene.now;
	m_scene.shot = shot;
	m_scene.t = 0;
	m_scene.seconds = seconds;
	for (View *p : { m_current.get(), m_next.get() })
		if (p) {
			apply(*p);
			if (!shot) // the page's view from here: aimed at the middle of its room (draw)
				p->skyLevel(1);
		}
	if (!shot)
		m_scene.now.reset();
	return Json::Value();
}

Json::Value Planetarium::seams(const Json::Value &intent)
{
	if (!intent.isObject() || !intent["shown"].isBool())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.seams takes { shown }" });
	m_seams = intent["shown"].asBool();
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			p->seams(m_seams);
	return Json::Value();
}

std::optional<planetarium::Planetarium::Pick> Planetarium::pick(double pageX, double pageY) const
{
	if (!m_current)
		return std::nullopt;
	const float k = m_opts.shell.scale();
	return m_current->pick(pageX * k, pageY * k);
}

std::optional<planetarium::OrbitCamera::Placed> Planetarium::camera() const
{
	if (!m_current)
		return std::nullopt;
	return m_current->camera().placed();
}

void Planetarium::camera(const planetarium::OrbitCamera::Placed &placed, double seconds)
{
	for (View *p : { m_current.get(), m_next.get() })
		if (p) {
			planetarium::OrbitCamera there = p->camera();
			there.put(placed);
			p->fly({ p->target(), std::nullopt, std::nullopt, std::nullopt, std::nullopt, seconds, there });
		}
}

void Planetarium::look(const planetarium::Look &look)
{
	m_look = look;
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			p->look(m_look);
}

void Planetarium::dayIn(double worldDays, int32_t worldYear)
{
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			p->day(p->system().dayFor(worldDays, worldYear), p->system().clock(p->tiled(), worldDays, worldYear).hour(worldDays - std::floor(worldDays)));
}

void Planetarium::path(std::optional<planetarium::Planetarium::Path> path)
{
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			p->path(path);
}

void Planetarium::hide()
{
	if (m_backdrop) {
		// back to the universe behind the menu, over the whole window
		m_view.reset();
		m_insets = Insets{};
		m_markers.clear();
		m_layer.reset();
		for (View *p : { m_current.get(), m_next.get() })
			if (p)
				p->layer(std::nullopt);
		ask(*m_backdrop);
		return;
	}
	m_wanted.reset();
	m_makingWanted = false;
	m_afterMade.clear();
	if (std::unique_ptr<View> &shown = m_current ? m_current : m_next) {
		m_parked = std::move(shown);
		m_looked = true;
		m_parkedAt = std::chrono::steady_clock::now();
	}
	m_current.reset();
	m_next.reset();
	m_asked = Json::Value();
}

void Planetarium::prepare(View::Opts body)
{
	if (shown() || m_parked)
		return;
	body.driver = m_opts.driver;
	m_parked = std::make_unique<View>(std::move(body));
	apply(*m_parked);
}

void Planetarium::idle(std::optional<std::pair<double, double>> player)
{
	if (!m_parked || shown())
		return;
	// closed a minute: back over the player, and only that ground and the
	// coarse planet kept (half a gig held for a map nobody's opening, else)
	if (m_parkedAt && std::chrono::steady_clock::now() - *m_parkedAt > TRIM_AFTER) {
		m_parkedAt.reset();
		m_looked = false;
		if (player) {
			m_parked->focus(player->first, player->second, std::nullopt);
			m_over = player;
		}
		m_parked->trim(m_screen);
	}
	// moved far enough to see other tiles (a hundredth of a radian: tens of
	// blocks): over them now, not on every step
	// (once looked through, it stays where it was left)
	if (player && !m_looked && (!m_over || std::abs(player->first - m_over->first) > 0.01 ||
			std::abs(std::remainder(player->second - m_over->second, 2 * M_PI)) > 0.01)) {
		m_parked->focus(player->first, player->second, std::nullopt);
		m_over = player;
	}
	// only its coarse planet while the game's played: its finer tiles are
	// built when it's opened (at 2 px cells then, building every tile a map would
	// show took the game's cores for seconds after Play: sprint 114)
	if (!m_parked->ready())
		m_parked->update(m_screen);
}

Json::Value Planetarium::show(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.show takes an object" });
	if (intent.isMember("markers"))
		m_markers = markersOf(intent["markers"]);
	if (intent.isMember("viewport"))
		viewport(intent["viewport"]);
	ask(intent["body"]);
	if (intent.isMember("focus"))
		focus(intent["focus"]);
	return Json::Value();
}

Json::Value Planetarium::focus(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.focus takes { latitude, longitude, altitude? } or { body }" });
	if (waiting()) {
		m_afterMade.push_back([this, intent] { focus(intent); });
		return Json::Value();
	}
	if (intent.isMember("body")) {
		// another body of the system, by its id
		if (!intent["body"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.focus: 'body' is a body's id" });
		for (View *p : { m_current.get(), m_next.get() })
			if (p)
				p->focusBody(bodyIndex(*p, intent["body"]));
		return Json::Value();
	}
	const double lat = needed(intent, "latitude"), lon = needed(intent, "longitude");
	const std::optional<double> altitude = number(intent, "altitude");
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			p->focus(lat, lon, altitude);
	return Json::Value();
}

size_t Planetarium::bodyIndex(const View &p, const Json::Value &id) const
{
	if (!id.isString())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium: a body is named by its id" });
	if (id.asString() == "star")
		return p.star();
	const auto &bodies = p.system().spec().bodies;
	for (size_t i = 0; i < bodies.size(); i++)
		if (bodies[i].id == id.asString())
			return i;
	err::fail(shell::errors::BadIntent, { .detail = "planetarium: no body '" + id.asString() + "' in this system" });
}

Json::Value Planetarium::fly(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.fly takes { body?, latitude?, longitude?, altitude? or radii?, seconds }" });
	if (waiting()) {
		m_afterMade.push_back([this, intent] { fly(intent); });
		return Json::Value();
	}
	const double seconds = needed(intent, "seconds");
	if (seconds < 0 || seconds > 60)
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.fly: a flight takes 0 to 60 seconds" });
	const std::optional<double> lat = number(intent, "latitude"), lon = number(intent, "longitude"),
			altitude = number(intent, "altitude"), radii = number(intent, "radii");
	if (altitude && radii)
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.fly: an altitude or radii, not both" });
	const bool lit = intent["lit"].isBool() && intent["lit"].asBool();
	if (lit && lat)
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.fly: lit, or a place, not both" });
	if (lat.has_value() != lon.has_value())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.fly: a place is a latitude and a longitude" });
	for (View *p : { m_current.get(), m_next.get() })
		if (p) {
			const size_t body = intent.isMember("body") ? bodyIndex(*p, intent["body"]) : p->target();
			// (lit: a little north of the line, past noon)
				p->fly({ body, lit ? std::optional<double>(0.35) : lat, lit ? std::optional<double>(p->litLongitude()) : lon, altitude, radii, seconds });
		}
	return Json::Value();
}

Json::Value Planetarium::layer(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer takes { overlay, date?, explored? }, { width, height, rgba } (the weather: base64 RGBA, the preview's layout), { inside: true } or { none: true }" });
	const bool inside = intent.isMember("inside");
	if (inside && !(intent["inside"].isBool() && intent["inside"].asBool()))
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: 'inside' is true or absent" });
	std::optional<View::Layer> layer;
	if (!inside && !intent.isMember("none") && intent.isMember("rgba")) {
		const double w = needed(intent, "width"), h = needed(intent, "height");
		if (w < 1 || h < 1 || w > 4096 || h > 4096 || w != std::floor(w) || h != std::floor(h))
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: a size is 1 to 4096 whole pixels" });
		if (!intent["rgba"].isString() || !base64_is_valid(intent["rgba"].asString()))
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: 'rgba' is base64" });
		const std::string bytes = base64_decode(intent["rgba"].asString());
		if (bytes.size() != (size_t)w * h * 4)
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: " + std::to_string(bytes.size()) + " bytes for a " + std::to_string((int)w) + "×" +
					std::to_string((int)h) + " image" });
		layer = View::Layer{ planetarium::Overlay::Biomes,
			std::make_shared<const planetarium::Painter::Opts::Image>(planetarium::Painter::Opts::Image{ (u32)w, (u32)h, std::vector<u8>(bytes.begin(), bytes.end()) }) };
	} else if (!inside && !intent.isMember("none")) {
		if (!intent["overlay"].isString())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: 'overlay' is an overlay's name" });
		const std::optional<planetarium::Overlay> overlay = planetarium::overlayNamed(intent["overlay"].asString());
		if (!overlay)
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: no overlay '" + intent["overlay"].asString() + "' is painted on the land" });
		layer = View::Layer{ *overlay, nullptr, number(intent, "date"), std::nullopt, 0 };
		if (layer->date && (*layer->date < 0 || *layer->date >= 1))
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: 'date' is 0 to 1, through the year" });
		if (intent.isMember("explored")) {
			// survival: what the player's seen (server/player.cpp's mask, a bit a cell)
			const Json::Value &e = intent["explored"];
			if (!e.isObject() || !e["grid"].isUInt() || e["grid"].asUInt() < 1 || e["grid"].asUInt() > 4096 ||
					!e["mask"].isString() || !base64_is_valid(e["mask"].asString()))
				err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: 'explored' is { grid, mask } (base64, a bit a cell)" });
			const std::string bytes = base64_decode(e["mask"].asString());
			const u32 grid = e["grid"].asUInt();
			if (bytes.size() * 8 != (size_t)grid * grid)
				err::fail(shell::errors::BadIntent, { .detail = "planetarium.layer: an explored mask of " + std::to_string(bytes.size()) + " bytes isn't a " +
						std::to_string(grid) + "² grid" });
			layer->explored = std::vector<u8>(bytes.begin(), bytes.end());
			layer->grid = grid;
		}
	}
	m_layer = layer;
	for (View *p : { m_current.get(), m_next.get() })
		if (p) {
			p->layer(layer);
			// cut open: the body the camera's round (or going to)
			p->cutaway(inside && p->heading() < p->star() ? std::optional<size_t>(p->heading()) : std::nullopt);
		}
	return Json::Value();
}

Json::Value Planetarium::frame(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.frame takes { left?, right?, top?, bottom? } (page pixels the page covers)" });
	Insets in;
	for (auto [name, field] : { std::pair{ "left", &in.left }, { "right", &in.right }, { "top", &in.top }, { "bottom", &in.bottom } }) {
		const std::optional<double> v = number(intent, name);
		if (v && *v < 0)
			err::fail(shell::errors::BadIntent, { .detail = std::string("planetarium.frame: '") + name + "' can't be negative" });
		*field = v.value_or(0); // an edge not given: the page covers none of it
	}
	m_insets = in;
	return Json::Value();
}

Json::Value Planetarium::markers(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.markers takes { markers }" });
	m_markers = markersOf(intent["markers"]);
	for (View *p : { m_current.get(), m_next.get() })
		if (p)
			p->markers(m_markers);
	return Json::Value();
}

Json::Value Planetarium::viewport(const Json::Value &intent)
{
	if (!intent.isObject())
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.viewport takes { x, y, width, height } (page pixels), or { whole: true }" });
	if (intent.isMember("whole")) {
		if (!intent["whole"].isBool() || !intent["whole"].asBool())
			err::fail(shell::errors::BadIntent, { .detail = "planetarium.viewport: 'whole' is true or absent" });
		m_view.reset(); // the whole window
		return Json::Value();
	}
	const Rect r{ needed(intent, "x"), needed(intent, "y"), needed(intent, "width"), needed(intent, "height") };
	if (r.width <= 0 || r.height <= 0)
		err::fail(shell::errors::BadIntent, { .detail = "planetarium.viewport: an empty rectangle" });
	m_view = r;
	return Json::Value();
}

bool Planetarium::handle(const SEvent &event)
{
	View *p = m_current ? m_current.get() : m_next.get();
	if (m_scene.shot == Shot::Home)
		return false; // a composed picture: not the mouse's to move
	// nor while the move to Play's runs: it always lands the planet where Play frames it
	if (m_scene.shot == Shot::Play && !m_held && m_scene.t < m_scene.seconds)
		return false;
	// then grabbed or wheeled, the camera's the mouse's from where it is
	if (m_scene.shot == Shot::Play && !m_held && event.EventType == EET_MOUSE_INPUT_EVENT &&
			(event.MouseInput.Event == EMIE_LMOUSE_PRESSED_DOWN || event.MouseInput.Event == EMIE_MOUSE_WHEEL)) {
		m_held = true;
		m_heldCentre = m_scene.now ? m_scene.now->centre : v2f();
	}
	return p && p->handle(event);
}

void Planetarium::draw(video::IVideoDriver *driver)
{
	{
		TF_ZONE("Planetarium: collect");
		collect();
	}
	const core::dimension2du screen = driver->getScreenSize();
	m_screen = v2u32(screen.Width, screen.Height);
	if (m_next) {
		// the old body stays until the new one is whole, if coarsely
		// its land uploaded a little a frame while it's made, so it's on the GPU when it swaps in
		m_next->update(v2u32(screen.Width, screen.Height));
		const bool warmed = m_current && m_next->warm(driver, WARM_MS);
		if (!m_current || (m_next->ready() && warmed)) {
			// the old one kept through the new one's first frame: what they share
			// (the galaxy's picture and stars) passes over, never made again
			// Play's camera carried over the same way in space: the planet and the
			// sky stay put, the new world's own ground and time of day under it
			// (not mid-move: the move's own framing has it then)
			if (m_current && m_scene.shot == Shot::Play && (m_held || m_scene.t >= m_scene.seconds)) {
				m_next->align(*m_current);
				if (!m_held)
					m_heldCentre = m_scene.now ? m_scene.now->centre : v2f();
				m_held = true;
			}
			m_retiring = std::move(m_current);
			m_current = std::move(m_next);
		}
	}
	tellMaking();
	if (!m_current)
		return;
	core::recti view(0, 0, screen.Width, screen.Height);
	if (m_view) {
		const float k = m_opts.shell.scale();
		view = core::recti((s32)std::lround(m_view->x * k), (s32)std::lround(m_view->y * k),
				(s32)std::lround((m_view->x + m_view->width) * k), (s32)std::lround((m_view->y + m_view->height) * k));
		view.clipAgainst(core::recti(0, 0, screen.Width, screen.Height));
	}
	// the picture as it is this frame: eased, leaned, turned, on the window's
	// shape; else the camera turned to put the planet in what the page leaves free
	if (m_scene.shot && !m_held)
		compose(*m_current);
	else if (m_held)
		m_current->aim(m_heldCentre + m_roomNow);
	else {
		// (in the view's own halves: it may be only part of the window)
		const float k = m_opts.shell.scale();
		const double w = std::max(1, view.getWidth()), h = std::max(1, view.getHeight());
		m_current->aim(v2f((f32)((m_insets.left - m_insets.right) * k / w), (f32)(-(m_insets.top - m_insets.bottom) * k / h)));
	}
	if (m_scene.shot == Shot::Home)
		m_pixels.draw(driver, view, [&](core::recti whole, float cell) {
			m_current->pixelArt(cell);
			m_current->draw(driver, whole);
		});
	else {
		m_current->pixelArt(0);
		m_current->draw(driver, view);
	}
	m_retiring.reset();
	tellHover(*m_current);
	if (const std::optional<std::optional<size_t>> chosen = m_current->takeChosen()) {
		Json::Value message;
		message["kind"] = "planetarium";
		message["event"] = "chosen";
		message["body"] = *chosen ? m_current->system().spec().bodies[**chosen].id : "star";
		m_opts.shell.send(message);
	}
	if (const std::optional<View::Pick> pick = m_current->takeClick()) {
		Json::Value message;
		message["kind"] = "planetarium";
		message["event"] = "picked";
		message["latitude"] = pick->latitude;
		message["longitude"] = pick->longitude;
		Json::Value cell;
		static const char *const REGIONS[] = { "segment", "cap", "core" };
		cell["region"] = REGIONS[(int)pick->cell.region];
		cell["index"] = pick->cell.index;
		cell["i"] = (Json::Int64)pick->cell.i;
		cell["j"] = (Json::Int64)pick->cell.j;
		cell["k"] = (Json::Int64)pick->cell.k;
		message["cell"] = cell;
		m_opts.shell.send(message);
	}
}

void Planetarium::tellHover(const View &p)
{
	const std::optional<View::Hover> &now = p.hovered();
	// moved under a pixel, it's the same as far as the page can tell
	const auto same = [](const View::Hover &a, const View::Hover &b) {
		return a.body == b.body && std::abs(a.at.X - b.at.X) < 1 && std::abs(a.at.Y - b.at.Y) < 1 &&
				std::abs(a.radius - b.radius) < 1;
	};
	if (now.has_value() == m_hovered.has_value() && (!now || same(*now, *m_hovered)))
		return;
	m_hovered = now;
	Json::Value message;
	message["kind"] = "planetarium";
	message["event"] = "hovered";
	message["body"] = Json::nullValue;
	if (now) {
		const float k = m_opts.shell.scale();
		Json::Value body;
		if (now->body) {
			const terragen::SystemBody &b = p.system().spec().bodies[*now->body];
			body["id"] = b.id;
			body["name"] = b.name;
			body["kind"] = terragen::KIND_NAMES[(int)p.system().cards()[*now->body].kind];
		} else {
			body["id"] = "star";
			body["name"] = "Star";
			body["kind"] = "star";
		}
		body["x"] = now->at.X / k;
		body["y"] = now->at.Y / k;
		body["radius"] = now->radius / k;
		message["body"] = body;
	}
	m_opts.shell.send(message);
}

} // namespace shell
