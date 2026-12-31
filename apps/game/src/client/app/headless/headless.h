// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/aware.h"
#include "src/client/app/headless/ears.h"
#include "src/client/app/headless/eye.h"
#include "src/client/app/headless/fit.h"
#include "src/client/app/headless/hands/hands.h"
#include "src/client/app/headless/hands/things.h"
#include "src/client/app/headless/link.h"
#include "src/client/app/headless/motor.h"
#include "src/client/app/headless/pace.h"
#include "src/client/app/headless/senses.h"
#include "src/client/app/headless/skills/skills.h"
#include "library/universe/entities/figure/figure.h"
#include "src/client/world/session/ui_values.h"
#include <csignal>
#include <memory>
#include <string>

class Camera;
class Client;
class GameGlobalShaderUniformSetterFactory;
class EventManager;
class IWritableItemDefManager;
class IWritableShaderSource;
class IWritableTextureSource;
class MyEventReceiver;
class NodeDefManager;
class RenderingEngine;
struct ItemVisualsManager;
struct MapDrawControl;

namespace headless {

/*
	A body (sprint 126): the game's client with no window, worn by a mind through terra. It joins
	a server on this machine as a player, by the run's secret (online/local.h), and moves by the
	same code a person's player does: the agent's commands become a PlayerControl, as keys and a
	mouse do in Game. Nothing is drawn: the video driver is the NULL one, there's no Chromium,
	and what it hears goes to no speaker (Ears). What it senses and what it was told go over the Link, a JSON line each, and what it's asked to do is a
	skill's (Skills). What it has of all that is its fit's to say (Fit).

	`terraverse --body --address <host> --port <n> --name <name> [--fit <json>]`, the secret in
	TERRA_LOCAL_SECRET. With an eye it draws as the game does, into a window nobody sees (Eye).
*/
class Headless
{
public:
	struct Opts
	{
		std::string address;
		unsigned short port;
		std::string name;
		// The run's secret: what the server's gate admits a body by.
		std::string secret;
		// What it senses and can do; with no eye it's blind (the NULL driver, nothing drawn).
		Fit fit;
		// Whether it says how it keeps up (Pace), a line a second.
		bool pace = false;
	};

	// Connected, its content received and its player in the world; or a thrown reason.
	static std::unique_ptr<Headless> boot(const Opts &o, volatile std::sig_atomic_t *kill);
	~Headless();

	// Worn until terra lets it go, the server drops it or the process is told to stop: its exit code.
	int run(volatile std::sig_atomic_t *kill);

private:
	explicit Headless(const Opts &o);
	void connect(const Opts &o, volatile std::sig_atomic_t *kill);
	// One message from terra; false when it says to leave.
	bool heard(const Json::Value &message, unsigned long long now);
	// What the client said since last step: a teleport turns the view, death respawns it. Whether the server moved it.
	bool events();
	// All it senses, said; and with it the truth, when that's kept.
	void sense(unsigned long long now, const PlayerControl &pressed);
	// What it's done with its hands this step: what's pressed, and what's moved from slot to slot.
	void handle(const Motor::Step &step);
	void refuse(const std::string &channel, unsigned long long seq, const std::string &why);
	// What the body is, said once it's in the world.
	Json::Value hello() const;

	std::unique_ptr<MyEventReceiver> m_receiver;
	std::unique_ptr<RenderingEngine> m_engine;
	std::unique_ptr<IWritableTextureSource> m_textures;
	std::unique_ptr<IWritableShaderSource> m_shaders;
	std::unique_ptr<IWritableItemDefManager> m_items;
	std::unique_ptr<NodeDefManager> m_nodes;
	std::unique_ptr<ItemVisualsManager> m_item_visuals;
	std::unique_ptr<EventManager> m_events;
	Ears m_ears;
	std::unique_ptr<MapDrawControl> m_draw;
	std::unique_ptr<figure::Library> m_motion; // what the figures it sees play: loaded before the client
	std::unique_ptr<Client> m_client;
	std::unique_ptr<Camera> m_camera;
	std::unique_ptr<Eye> m_eye;
	Link m_link;
	Motor m_motor;
	Fit m_fit;
	UiValues m_told; // what the server's told its page
	Happened m_happened; // since the last step
	// each made once it's connected, and after what it's handed
	std::unique_ptr<Hands> m_hands;
	std::unique_ptr<Things> m_things;
	std::unique_ptr<Aware> m_aware; // none for a fit with nothing that goes by what's about
	std::unique_ptr<Senses> m_senses;
	std::unique_ptr<Skills> m_skills; // none for a fit with none: nothing's worked out for them
	std::unique_ptr<Pace> m_pace; // when asked
};

// --body: boot a body from the command line's address, port, name and fit, run it, and its exit code.
// The command line's say, unchecked: what runBody reads a body's Opts from.
struct BodyArgs
{
	std::string address;
	unsigned short port;
	std::string name;
	std::string fit; // JSON (Fit), or empty: every sense and skill, and no eye
	bool pace;
};
int runBody(const BodyArgs &args);

} // namespace headless
