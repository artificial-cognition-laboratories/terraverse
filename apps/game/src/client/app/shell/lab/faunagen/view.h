// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/common/orbit.h"
#include "src/client/app/shell/lab/faunagen/flight.h"
#include "src/client/app/shell/lab/faunagen/grounds.h"
#include "src/client/app/shell/lab/faunagen/looks.h"
#include "src/client/app/shell/lab/faunagen/specimen.h"
#include "src/client/views/scenes/quads.h"
#include <IEventReceiver.h>
#include <rect.h>
#include <memory>
#include <optional>

namespace video { class IVideoDriver; }

namespace lab::faunagen {

/*
	One creature moving, drawn in a box of the window where the page leaves
	room: on a treadmill of ground (it walks on; the ground under it is laid
	round wherever it's got to), beside a figure for scale, the camera
	following it. The main view's camera is turned and zoomed by the mouse, and
	a click on its ground sends it walking there (a bird in the air, landing
	there); a thumbnail's is held, side on. Every view is drawn live each frame: a creature is a few thousand
	quads, and it's the moving that's being judged.
*/
class View
{
public:
	enum class Camera { Turned, Held };
	struct Opts
	{
		Camera camera;
	};
	explicit View(Opts opts);

	// Window pixels; an empty box hides it.
	void place(core::recti rect) { m_rect = rect; }
	const core::recti &rect() const { return m_rect; }
	// What it shows, by its hash: a new one starts standing where the last was.
	void show(uint64_t hash, const Specimen &specimen);

	// How it's walked: its speed (m/s, no faster than its top), turning (radians/s), over which ground. Sent
	// somewhere (a click on the ground), it walks there instead, and stands once it's arrived.
	struct Walk
	{
		float speed;
		float turn;
		Ground ground;
	};
	// How it's drawn: a new look makes its model again.
	void look(Look look);
	// It moved on `dt` seconds.
	void step(float dt, const Walk &walk);
	void draw(video::IVideoDriver *driver);
	// The mouse in its box (a turned camera's): drag turns, the wheel zooms, a click on the ground sends it there.
	// Whether it took it.
	bool handle(const SEvent &event);

	// A bird standing takes off; one flying comes down under its circle.
	void fly();
	bool canFly() const { return m_flight != nullptr; }
	bool flying() const { return m_flight && m_flight->flying(); }
	// A blow, as the game's creatures strike (a biped's arms raised and brought down).
	void strike() { m_blow = 0; }

	// What it's doing, walking or flying, and what it is (null before show).
	std::optional<fauna::Walker::Readout> readout() const;
	std::optional<fauna::Flyer::Readout> flight() const;
	const fauna::Rig *rig() const { return m_rig.get(); }

private:
	void lay(const GroundRow &ground);
	// Its pose this step, walking as it's told (or where it was sent), or flying where its flight takes it
	const fauna::Pose &walked(float dt, const Walk &walk, const GroundRow &ground);
	const fauna::Pose &flown(float dt, const GroundRow &ground);
	void model();
	// Where it's walking this frame, if it's been sent somewhere: its speed and heading
	struct Going
	{
		float speed, heading;
	};
	std::optional<Going> going(float dt, float speed);
	void pick(v2s32 pixel);
	// How far its camera's turned round with it: a held one keeps side on
	float turn() const { return m_opts.camera == Camera::Held ? m_heading : 0; }
	void marker(const GroundRow &ground);

	Opts m_opts;
	core::recti m_rect;
	std::optional<uint64_t> m_hash;
	fauna::Coat m_coat{};
	std::unique_ptr<fauna::Rig> m_rig;         // (the walker holds it)
	std::unique_ptr<fauna::Walker> m_walker;
	std::unique_ptr<fauna::Flyer> m_flyer;     // a bird's
	std::unique_ptr<Flight> m_flight;          // a bird's: where it flies
	Look m_look = Look::Cubes;
	std::unique_ptr<fauna::Model> m_model;     // its cubes (none for its bones)
	float m_blow = -1; // s into a blow (−1: none)
	v3f m_at{ 0, 0, 0 };
	float m_heading = 0;
	float m_air = 0;                           // its hips' height, flying
	const GroundRow *m_ground = nullptr;
	std::optional<v3f> m_laid;                 // where the ground was last laid round
	std::optional<v3f> m_to;                   // where it was sent (none: it walks on, as the walk says)
	bool m_arrived = false;                    // it's been there, and stands
	shell::Quads m_land, m_body, m_figure, m_marker;
	u64 m_versions = 0;
	v3f m_target{ 0, 0.5f, 0 };                // what the camera looks at, following it
	float m_fit = 3;                           // how far back shows all of it
	Orbit m_orbit;
};

} // namespace lab::faunagen
