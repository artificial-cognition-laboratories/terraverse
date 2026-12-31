// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/headless.h"
#include "src/client/render/shaders/daylight.h"
#include "src/client/render/effects/lights.h"
#include "src/client/world/player/motion.h"
#include "src/client/app/headless/rig.h"
#include "src/client/app/headless/truth.h"
#include "src/client/views/game/view/world_view.h"
#include "src/client/app/clientevent.h"
#include "src/client/app/input/event_manager.h"
#include "src/client/app/input/inputhandler.h"
#include "src/client/render/items/item_visuals_manager.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/render/renderingengine.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/render/shaders/world_uniforms.h"
#include "src/engine/platform/system/filesys.h"
#include "src/client/render/textures/texturesource.h"
#include "src/client/views/game/camera.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/body.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/content/particles.h"
#include "src/engine/runtime/state/environment/skyparams.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/platform/network/address.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/util/text/string.h"
#include "src/engine/platform/system/porting.h"
#include <chrono>
#include <cstdio>
#ifdef _WIN32
	#include <process.h>
	#define getpid _getpid
#else
	#include <unistd.h>
#endif
#include <cstdlib>
#include <thread>

namespace headless {

namespace {

// How often a body steps, s: a client's frame, at a person's 60.
constexpr float STEP = 1.0f / 60;
// How far round it a body has the world, nodes: what it senses, and room to move into.
constexpr float REACHED = 32;
// How far a seeing body has the world, nodes; and one with skills, that finds its way.
constexpr float SEEN = 96, KNOWN = 64;
// The crack texture's frames, for the shaders (Game counts crack_anylength.png's; a body digs unseen).
constexpr int CRACK_FRAMES = 5;
// Stretches of sound a second, unless its fit says.
constexpr float HEARS = 5;
// Over its feet, nodes: its eyes.
constexpr float EYE = 1.6f;
constexpr float RAD = 0.01745329f;
// How long the server has to let it in, and then to send its content, s.
constexpr float CONNECTING = 10, RECEIVING = 120;

void discard(ClientEvent &event);
std::string pictures(const std::string &name);

} // namespace

std::unique_ptr<Headless> Headless::boot(const Opts &o, volatile std::sig_atomic_t *kill)
{
	if (o.fit.eye) {
		// a GL context by EGL, with no display: SDL's offscreen driver, a window nobody sees
#ifdef _WIN32
		_putenv_s("SDL_VIDEODRIVER", "offscreen");
#else
		setenv("SDL_VIDEODRIVER", "offscreen", 1);
#endif
		g_settings->set("video_driver", "opengl3");
		g_settings->setU16("screen_w", o.fit.eye->width);
		g_settings->setU16("screen_h", o.fit.eye->height);
		g_settings->setBool("fullscreen", false);
		g_settings->setBool("autosave_screensize", false);
	} else {
		// blind: the NULL video driver composes what it must on the CPU, and draws nothing
		g_settings->set("video_driver", "null");
	}
	g_settings->setBool("enable_sound", false);
	std::unique_ptr<Headless> body(new Headless(o));
	body->connect(o, kill);
	return body;
}

Headless::Headless(const Opts &o) :
	m_receiver(std::make_unique<MyEventReceiver>()),
	m_engine(std::make_unique<RenderingEngine>(m_receiver.get())),
	m_textures(createTextureSource()),
	m_shaders(createShaderSource()),
	m_items(createItemDefManager()),
	m_nodes(createNodeDefManager()),
	m_item_visuals(std::make_unique<ItemVisualsManager>()),
	m_events(std::make_unique<EventManager>()),
	m_draw(std::make_unique<MapDrawControl>()),
	m_fit(o.fit)
{
	// what it asks the server for: the world near it, not a person's view to the horizon
	m_draw->wanted_range = m_fit.skills && m_fit.skills->empty() ? REACHED : KNOWN;
}

Headless::~Headless()
{
	if (m_client) {
		m_client->Stop();
		while (!m_client->isShutdown())
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}
	// the client before what it was handed, as Game has it
	m_skills.reset();
	m_senses.reset();
	m_aware.reset();
	m_things.reset();
	m_hands.reset();
	m_eye.reset();
	m_client.reset();
	m_camera.reset();
	if (m_engine)
		m_engine->finalize();
}

void Headless::connect(const Opts &o, volatile std::sig_atomic_t *kill)
{
	Address address(0, 0, 0, 0, o.port);
	address.Resolve(o.address.c_str());
	m_motion = loadMotion();
	m_client = std::make_unique<Client>(o.name.c_str(), o.secret, *m_draw, m_textures.get(), m_shaders.get(),
			m_items.get(), m_nodes.get(), &m_ears.heard(), m_events.get(), m_engine.get(), m_item_visuals.get(), *m_motion);
	m_client->connect(address, o.address);

	// let in, or refused with the gate's reason
	float waited = 0;
	while (m_client->getState() < LC_Init) {
		if (*kill)
			throw BaseException("body: stopped while connecting");
		if (m_client->accessDenied())
			throw BaseException("body: refused: " + m_client->accessDeniedReason());
		if (waited > CONNECTING)
			throw BaseException("body: " + o.address + ":" + std::to_string(o.port) + " didn't answer");
		m_client->step(STEP);
		std::this_thread::sleep_for(std::chrono::duration<float>(STEP));
		waited += STEP;
	}
	waited = 0;
	while (!(m_client->mediaReceived() && m_client->itemdefReceived() && m_client->nodedefReceived())) {
		if (*kill)
			throw BaseException("body: stopped while receiving the server's content");
		if (m_client->accessDenied() || m_client->getState() < LC_Init)
			throw BaseException("body: the server let it go: " + m_client->accessDeniedReason());
		if (waited > RECEIVING)
			throw BaseException("body: the server's content didn't come");
		m_client->step(STEP);
		std::this_thread::sleep_for(std::chrono::duration<float>(STEP));
		waited += STEP;
	}
	// the world's shaders, as Game adds them (render/shaders/world_uniforms.h)
	GameGlobalShaderUniformSetterFactory *uniforms = nullptr;
	DaylightUniforms *daylight = nullptr;
	EffectLightUniforms *effect_lights = nullptr;
	if (o.fit.eye) {
		m_shaders->addShaderConstantSetter(createNodeShaderConstantSetter());
		auto made = std::make_unique<GameGlobalShaderUniformSetterFactory>(m_client.get(), CRACK_FRAMES);
		uniforms = made.get();
		m_shaders->addShaderUniformSetterFactory(std::move(made));
		m_shaders->addShaderUniformSetterFactory(std::make_unique<FogShaderUniformSetterFactory>());
		auto lit = std::make_unique<DaylightUniforms>();
		daylight = lit.get();
		m_shaders->addShaderUniformSetterFactory(std::move(lit));
		auto glow = std::make_unique<EffectLightUniforms>();
		effect_lights = glow.get();
		m_shaders->addShaderUniformSetterFactory(std::move(glow));
		ShadowRenderer::preInit(m_shaders.get()); // as Game, before the content's shaders are made
		// a seeing body has the world as far as it can see, not only round it
		m_draw->wanted_range = SEEN;
	}
	m_client->afterContentReceived();
	m_camera = std::make_unique<Camera>(*m_draw, m_client.get(), m_engine.get());
	m_client->setCamera(m_camera.get());
	if (o.fit.eye)
		m_eye = std::make_unique<Eye>(Eye::Opts{ /* client */ *m_client, /* engine */ *m_engine, /* shaders */ *m_shaders,
			/* textures */ *m_textures, /* camera */ *m_camera, /* uniforms */ *uniforms, /* daylight */ *daylight, /* effect_lights */ *effect_lights,
			/* dir */ pictures(o.name), /* size */ { o.fit.eye->width, o.fit.eye->height }, /* rate */ o.fit.eye->rate, /* draw */ *m_draw });
	m_hands = std::make_unique<Hands>(Hands::Opts{ .client = *m_client, .told = m_told });
	m_things = std::make_unique<Things>(Things::Opts{ .client = *m_client, .told = m_told });
	m_senses = std::make_unique<Senses>(Senses::Opts{ .fit = m_fit });
	const bool skilled = !m_fit.skills || !m_fit.skills->empty();
	if (skilled || m_senses->has("around"))
		m_aware = std::make_unique<Aware>(Aware::Opts{ .client = *m_client, .knows = m_fit.knows });
	if (skilled)
		m_skills = std::make_unique<Skills>(Skills::Opts{ .client = *m_client, .fit = m_fit, .aware = *m_aware, .hands = *m_hands, .things = *m_things, .told = m_told });
	// (the sound itself only for a fit that asks for it by name: it costs a device, and a machine may have none)
	if (m_fit.senses && m_fit.senses->count("hearing"))
		m_ears.open({ .dir = pictures(o.name) + "-ears", .rate = m_fit.senses->at("hearing").rate.value_or(HEARS) }, *m_nodes);
	if (o.pace)
		m_pace = std::make_unique<Pace>(Pace::Opts{ /* client */ *m_client });
}

int Headless::run(volatile std::sig_atomic_t *kill)
{
	using clock = std::chrono::steady_clock;
	const auto started = clock::now();
	auto next = started;
	bool said_hello = false;
	for (;;) {
		next += std::chrono::duration_cast<clock::duration>(std::chrono::duration<float>(STEP));
		std::this_thread::sleep_until(next);
		const auto began = clock::now();
		const unsigned long long now = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - started).count();
		if (*kill || m_link.closed())
			return 0;
		while (std::optional<Json::Value> message = m_link.take())
			if (!heard(*message, now))
				return 0;
		if (m_client->accessDenied() || m_client->getState() < LC_Init) {
			Json::Value gone;
			gone["t"] = "gone";
			gone["why"] = m_client->accessDeniedReason().empty() ? "the server dropped it" : m_client->accessDeniedReason();
			m_link.say(gone);
			return 1;
		}
		const bool put = events();
		LocalPlayer *player = m_client->getEnv().getLocalPlayer();
		m_motor.turn(player->takePlanetTurn());
		// what the client's threads asked of the main thread: textures and shaders made here (Game::processQueues)
		m_textures->processQueue();
		m_shaders->processQueue();
		m_told.take(*m_client);
		m_happened = { .hurts = m_client->takeHurts(), .sounds = m_ears.take() };
		if (m_aware && said_hello) {
			const v3f foot = player->getPosition() / BS;
			m_aware->step({ .at = foot + v3f(0, EYE, 0), .yaw = m_motor.yaw() * RAD, .pitch = m_motor.pitch() * RAD }, foot, STEP);
		}
		Skills::Did did;
		if (m_skills && said_hello)
			did = m_skills->step(STEP, m_motor.yaw(), m_motor.pitch(), put, m_happened);
		const Motor::Step step = m_motor.step(STEP, now, did.driven);
		PlayerControl control = step.control;
		m_client->setPlayerControl(control);
		if (step.jumps) // (presses, beside what's held: as Game's keys)
			m_client->getBody().pressJump();
		if (step.crouches)
			m_client->getBody().pressCrouch();
		if (said_hello)
			handle(step);
		if (step.used) // a door in a skill's way, as F does looking at it
			m_client->interact(INTERACT_ACTIVATE, PointedThing(*step.used, *step.used, *step.used, intToFloat(*step.used, BS), v3f(0, 1, 0), 0, 0, PointabilityType::POINTABLE));
		m_client->step(STEP);

		// in the world once the server's placed it and sent its own entity: then it's somebody
		if (!said_hello) {
			if (m_client->getState() != LC_Ready || !player->getCAO())
				continue;
			m_link.say(hello());
			said_hello = true;
		}
		for (const Motor::Applied &a : step.applied) {
			Json::Value applied;
			applied["t"] = "applied";
			applied["ch"] = a.channel;
			applied["seq"] = Json::UInt64(a.seq);
			applied["at"] = Json::UInt64(now);
			for (float v : a.values)
				applied["v"].append(v);
			m_link.say(applied);
		}
		for (Json::Value &update : did.said) {
			update["t"] = "skill";
			m_link.say(update);
		}
		if (did.reflex) {
			Json::Value reading;
			reading["t"] = "read";
			reading["ch"] = "/reflexes";
			reading["at"] = Json::UInt64(now);
			reading["text"] = *did.reflex;
			m_link.say(reading);
		}
		sense(now, control);
		if (m_eye)
			if (std::optional<Json::Value> seen = m_eye->see(now, STEP)) {
				(*seen)["t"] = "read";
				m_link.say(*seen);
			}
		if (m_pace)
			m_pace->step(std::chrono::duration<double, std::milli>(clock::now() - began).count(), now);
	}
}

bool Headless::heard(const Json::Value &message, unsigned long long now)
{
	const std::string kind = message["t"].asString();
	if (kind == "leave")
		return false;
	if (kind == "say") {
		m_client->sendChatMessage(utf8_to_wide(message["text"].asString()));
		return true;
	}
	// what a page would send (sprint 187): a mod's panel asked, or closed. A body reads no page: its mind
	// knows what it was shown from the server, and asks as a player's page asks
	if (kind == "ui") {
		Json::StreamWriterBuilder writer;
		writer["indentation"] = "";
		m_client->sendUiEvent(message["name"].asString(), Json::writeString(writer, message["payload"]));
		return true;
	}
	if (kind == "skill" || kind == "cancel") {
		const std::string id = message["id"].asString();
		if (m_skills && kind == "skill")
			m_skills->ask(id, message["name"].asString(), message["args"]);
		else if (m_skills)
			m_skills->cancel(id);
		else {
			Json::Value no;
			no["t"] = "skill";
			no["id"] = id;
			no["state"] = "failed";
			no["error"] = "this body has no skills";
			no["result"]["outcome"] = "unknown_skill";
			m_link.say(no);
		}
		return true;
	}
	if (kind == "cmd") {
		std::vector<float> values;
		for (const Json::Value &v : message["v"])
			values.push_back(v.asFloat());
		const std::string channel = message["ch"].asString();
		const std::optional<std::string> why = !m_fit.muscles ? std::optional<std::string>("this body's fit gives it no muscles: its skills move it") : m_motor.accept(channel, message["seq"].asUInt64(), values, now);
		if (!why && m_skills && (channel == "/legs" || channel == "/look" || channel == "/hands"))
			m_skills->takeOver();
		if (why)
			refuse(channel, message["seq"].asUInt64(), *why);
		return true;
	}
	throw BaseException("body: terra sent a message it has no word for: " + kind);
}

void Headless::handle(const Motor::Step &step)
{
	if (step.slot)
		if (const std::optional<std::string> why = m_things->hold(*step.slot))
			refuse("/hold", step.slot_seq, *why);
	if (step.move)
		if (const std::optional<std::string> why = m_things->move(*step.move))
			refuse("/items", step.move_seq, *why);
	m_hands->step(STEP, m_motor.yaw(), m_motor.pitch(), step.hands);
}

void Headless::refuse(const std::string &channel, unsigned long long seq, const std::string &why)
{
	Json::Value refused;
	refused["t"] = "refused";
	refused["ch"] = channel;
	refused["seq"] = Json::UInt64(seq);
	refused["why"] = why;
	m_link.say(refused);
}

bool Headless::events()
{
	bool put = false;
	while (m_client->hasClientEvents()) {
		std::unique_ptr<ClientEvent> event(m_client->getClientEvent());
		switch (event->type) {
		case CE_PLAYER_FORCE_MOVE:
			m_motor.face(event->player_force_move.yaw, event->player_force_move.pitch);
			put = true;
			break;
		case CE_DEATHSCREEN_LEGACY:
			// a body gets up again at once: its death is in /interoception, and the respawn is the server's
			m_client->sendRespawnLegacy();
			break;
		default:
			// the sky's events: drawn by a seeing body's eye; for a blind one only the light they set
			if (m_eye && m_eye->heard(*event))
				break;
			WorldView::light(*m_client, *event);
			discard(*event);
			break;
		}
	}
	return put;
}

void Headless::sense(unsigned long long now, const PlayerControl &pressed)
{
	const Moment moment{ .client = *m_client, .player = *m_client->getEnv().getLocalPlayer(), .dtime = STEP, .yaw = m_motor.yaw(), .pitch = m_motor.pitch(),
		.happened = m_happened, .hands = *m_hands, .things = *m_things, .told = m_told, .aware = m_aware.get() };
	bool measured = false;
	for (Json::Value &reading : m_senses->read(now, moment)) {
		measured |= reading.isMember("v");
		if (m_aware && reading["ch"] == "/chat")
			m_aware->others.spoke(reading["text"]["from"].asString());
		reading["t"] = "read";
		m_link.say(reading);
	}
	if (std::optional<Json::Value> heard = m_ears.listen(*m_client, now, STEP, m_motor.yaw(), m_motor.pitch())) {
		(*heard)["t"] = "read";
		m_link.say(*heard);
	}
	if (!m_fit.truth || !measured)
		return;
	// the truth beside what was measured, at the same stamp: what a recording is scored by
	Json::Value so;
	so["t"] = "truth";
	so["at"] = Json::UInt64(now);
	so["v"] = truth::values(*m_client->getEnv().getLocalPlayer(), pressed, m_motor.yaw(), m_motor.pitch());
	m_link.say(so);
}

Json::Value Headless::hello() const
{
	const LocalPlayer *player = m_client->getEnv().getLocalPlayer();
	Json::Value hello;
	hello["t"] = "hello";
	hello["name"] = player->getName();
	hello["step"] = STEP * 1000;
	// its skeleton: the figure the game draws, resting (rig.h); how it's posed comes on /joints
	hello["frames"] = rig::frames(figure::Skeleton{}.place(0, figure::Joints{}, 0, nullptr));
	hello["senses"] = m_senses->declared();
	if (m_eye)
		hello["senses"].append(m_eye->declared());
	if (m_fit.senses && m_fit.senses->count("hearing"))
		hello["senses"].append(m_ears.declared());
	if (m_skills && m_skills->reflexes())
		hello["senses"].append(Skills::reflexesSaid());
	hello["controls"] = Motor::declared(m_fit.muscles);
	hello["skills"] = m_skills ? m_skills->declared() : Json::Value(Json::arrayValue);
	hello["truth"] = m_fit.truth ? truth::components() : Json::Value(Json::arrayValue);
	return hello;
}

int runBody(const BodyArgs &args)
{
	const Fit fit = args.fit.empty() ? Fit{} : Fit::read(args.fit);
	const char *secret = std::getenv("TERRA_LOCAL_SECRET");
	if (!secret || !*secret)
		throw BaseException("body: no run secret (TERRA_LOCAL_SECRET): only terra starts a body");
	volatile std::sig_atomic_t *kill = porting::signal_handler_killstatus();
	std::unique_ptr<Headless> body = Headless::boot({ args.address, args.port, args.name, secret, fit, args.pace }, kill);
	// said before the body's torn down: a teardown that fails too would leave its reason unsaid
	try {
		return body->run(kill);
	} catch (const std::exception &e) {
		errorstream << "body: stopped: " << e.what() << std::endl;
		throw;
	}
}

namespace {

// Its own folder for its pictures: shared memory where there is some, so they're never on a disk.
std::string pictures(const std::string &name)
{
	const std::string base = fs::IsDir("/dev/shm") ? "/dev/shm" : fs::TempPath();
	return base + DIR_DELIM "terraverse-bodies" DIR_DELIM + name + "-" + std::to_string(getpid());
}

// What a ClientEvent owns: a body acts on none of these, so each is let go.
void discard(ClientEvent &event)
{
	switch (event.type) {
	case CE_SHOW_FORMSPEC:
		delete event.show_formspec.formspec;
		delete event.show_formspec.formname;
		break;
	case CE_SPAWN_PARTICLE:
		delete event.spawn_particle;
		break;
	case CE_ADD_PARTICLESPAWNER:
		delete event.add_particlespawner.p;
		break;
	case CE_HUDADD:
		delete event.hudadd;
		break;
	case CE_HUDCHANGE:
		delete event.hudchange;
		break;
	case CE_SET_SKY:
		delete event.set_sky;
		break;
	case CE_SET_SUN:
		delete event.sun_params;
		break;
	case CE_SET_MOON:
		delete event.moon_params;
		break;
	case CE_SET_STARS:
		delete event.star_params;
		break;
	default:
		break;
	}
}

} // namespace

} // namespace headless
