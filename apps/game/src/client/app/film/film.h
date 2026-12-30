// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/film/exposure.h"
#include "src/client/app/film/order.h"
#include "src/client/app/film/overlay.h"
#include "src/client/app/film/quiet.h"
#include "src/client/app/film/plate.h"
#include "src/client/app/film/reel.h"
#include <functional>
#include <memory>
#include <optional>

class Camera;
class Client;
class Turns;
class IrrlichtDevice;

/*
	A shot (sprint 207): the camera taken from the player and flown along a track, with what's over
	the picture, as the server asks (`player.camera.play`, a mod's film). Two ways:

	Played: live, over its seconds, for whoever's there. Their body stays where it is, and a key ends it.

	Filmed (an Order with a Take; only in a game started to film, the config's `film`): each frame is a
	length of time, however long it takes. The player goes unseen with the camera, so the land comes.
	Once that's all there the clock's held and the server steps only in turn with us: for each frame
	the time moves on, the server steps, what it did is heard, the world's drawn, and drawn again until
	nothing in it is still arriving, then read back. What's over it is drawn by the page and taken
	once the page's own mark says it's that frame's.

	Game calls, in each of its frames: `tick`, `aim` before its camera's update, `exposed` with the
	world drawn and nothing over it, `shown` with the page drawn too. All on the main thread.
*/
namespace film {

class Film
{
public:
	struct Opts
	{
		Client &client;
		Camera &camera;
		IrrlichtDevice &device;
		Turns *turns; // the server's, in this process; none: a friend's world, where nothing's filmed
		bool filming; // this game was started to film
		std::function<void(const Json::Value &)> page; // the page's `film` value
		std::function<void()> end; // the last shot's done: the game can close
	};
	explicit Film(Opts o);
	~Film();

	// A frame begins, `dtime` s after the last: how far the world goes in it
	float tick(float dtime);
	// Where the camera is, `dtime` after the last
	void aim(float dtime);
	// The world's drawn, and nothing over it
	void exposed(video::IVideoDriver *driver);
	// And the page
	void shown(video::IVideoDriver *driver);
	// A played shot ended by who's watching
	void skip();

	bool on() const { return m_state != State::Idle; }
	bool filming() const { return on() && m_order.take.has_value(); }
	// Whether this frame's worth drawing the world for (not while the page is waited on, or a frame's passed over)
	bool wantsWorld() const { return !(m_state == State::Titling || m_passing); }

private:
	enum class State { Idle, Playing, Warming, Rolling, Exposing, Titling };

	void unseen(bool gone);
	void hear();                 // what the server's said of the camera
	void begin(Order order);
	void finish(bool skipped);
	void turn(float dt);         // the server stepped, and all it said heard
	float to(float t);           // the shot's time moved on: by how much
	float exposing();
	float nextFrame();
	std::string arriving() const; // what's still on its way, for the log
	void keep(Picture picture);  // a frame done: written
	std::optional<v3f> body(u16 id) const; // nodes
	bool clear(const v3f &at) const;
	void sky(float t);
	float at(u32 frame, u32 sub) const; // s into the shot

	Opts o;
	State m_state = State::Idle;
	Order m_order;
	std::optional<camera::Flown> m_flown;
	std::optional<camera::Trail> m_places_trail, m_looks_trail;
	v3f m_places_from, m_looks_from;
	std::unique_ptr<Overlay> m_overlay;
	std::unique_ptr<Reel> m_reel;
	Quiet m_quiet;
	Exposure m_exposure;
	std::optional<Picture> m_taken; // the picture just read, kept if its frame turns out quiet
	Picture m_under;                // the frame developed, what's over it still to come
	Plate m_plate;                  // it, back on the card to be drawn over
	float m_t = 0;                  // s into the shot
	float m_warm = 0, m_still = 0;  // s warming, and quiet in a row
	u32 m_frame = 0, m_sub = 0, m_tries = 0;
	u32 m_page = 0;                 // the page's frame, counted over every shot
	bool m_passing = false;         // a frame no one asked for
	bool m_action = false;          // the server's said the action's begun
	u32 m_heard = 0;                // the last step the server's said it took
	u64 m_base = 0;                 // the clock as the shot began, ms
	u32 m_shots = 0;
	// what's wrong with it, told back
	u32 m_late = 0;                 // frames kept with something still on its way
	std::vector<float> m_buried;    // s at which the camera's inside something
};

} // namespace film
