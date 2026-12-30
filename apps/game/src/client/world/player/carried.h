// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/arms/src/works.h"
#include "library/universe/entities/figure/src/aim.h"
#include "src/engine/build/define/items/moving.h"
#include <SColor.h>
#include <functional>
#include <optional>
#include <set>
#include <vector>

namespace arms::told { struct Told; }
namespace scene { class IMeshSceneNode; class ISceneManager; class ISceneNode; }
namespace video { class ITexture; }

/*
	A gun in a figure's hands (sprint 208): its body and each of its moving parts as a node of its own, where its works
	have them this frame (arms::works), and what holding it does to the pose (figure::AimIn): the shot's shove, brought down to
	be loaded, a hand on its bolt. It's told what the gun does: by the server for others (AO_CMD_GUN), by Firing
	at once for the player's own.
*/
class Carried
{
public:
	struct Opts
	{
		scene::ISceneManager &smgr;
		scene::ISceneNode *parent;    // the figure's root
		video::ITexture *white;
		const std::function<void(scene::ISceneNode *)> &material;
		const voxels::Voxels &whole;  // with its handles
		const moving::Works &works;   // no pieces: the whole's its body
	};
	explicit Carried(Opts o);
	~Carried();
	Carried(const Carried &) = delete;
	Carried &operator=(const Carried &) = delete;

	// What it's doing, from now.
	void told(const arms::told::Told &t);
	// Whether a round's in it, as whoever holds it knows.
	void loaded(bool is) { m_state.loaded = is; }

	// A frame on: its works moved, and how it's to be held (the view's `pitch`, radians; `sights` 0..1).
	figure::AimIn step(float dtime, float pitch, float sights);
	// Stood there: the gun's frame in the figure's (nodes).
	void place(const core::matrix4 &frame, v3f lift);
	void light(video::SColor colour);
	void show(bool on);

	float zoom() const { return m_zoom; }
	// Its muzzle, in the scene (BS, about the camera offset).
	v3f muzzle() const;

private:
	struct Drawn
	{
		arms::works::Part part;
		scene::IMeshSceneNode *node;
		v3f at, by, turn; // where it is at rest, how far it goes (BS), how far it turns (degrees)
		v3f grab;         // where a hand takes it, at rest (nodes)
		// a bow's string is two, each from a tip of it to the hand: which way the other tip is, and how long the whole
		std::optional<v3f> along;
	};
	void draw(const moving::Piece &piece, const std::function<void(scene::ISceneNode *)> &material, video::ITexture *white, scene::ISceneManager &smgr);
	std::optional<figure::HandTo> onto(const arms::works::Hand &h) const;

	scene::ISceneNode *m_frame;
	v3f m_middle;          // the whole's, in cells: its frame's zero
	float m_per_metre;
	std::vector<Drawn> m_drawn;
	std::set<arms::works::Part> m_has;
	figure::AimIn m_aim;   // at rest
	arms::works::State m_state;
	std::optional<float> m_takes; // s the loading under way does
	float m_draws = 0;     // s its string takes to draw; 0: it isn't being
	float m_draw_takes, m_recoil, m_zoom;
	float m_spin = 0;      // its barrels' speed, shots a second
	v3f m_muzzle;          // in its frame (BS)
};
