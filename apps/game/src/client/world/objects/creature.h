// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "library/universe/entities/fauna/faunagen/faunagen.h"
#include <SColor.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace scene { class ISceneManager; class ISceneNode; class IMeshSceneNode; struct SMesh; }
namespace video { class ITexture; }

/*
	A creature drawn (sprint 177): the visual "creature" of an object, its
	body as its object carries it (the specimen, whole), posed each frame by how it moves, as
	the faunagen lab poses it: the fauna library's Walker plants its feet on
	the map's ground and its cubes are drawn where its bones are. The server
	only moves it; nothing of its pose goes over the wire.
*/
class CreatureVisual
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
		scene::ISceneNode *parent;  // the object's: what it's drawn in
		video::ITexture *white;     // its cubes' texture (their colours are its vertices')
		std::function<void(scene::ISceneNode *)> material; // the object's shader, set on its mesh
		const std::string &creature; // its body (creatures::specimen::line); throws std::runtime_error for one that isn't
	};
	explicit CreatureVisual(Opts opts);
	~CreatureVisual();

	struct Step
	{
		float dt;
		v3f at;        // its feet, BS: where its object is drawn
		float heading; // radians: 0 along +z, a quarter turn +x
		std::function<float(v3f at)> ground; // the ground's height (nodes) under a place (BS)
		v3f eye;   // the camera, BS
		v3f look;  // where it looks, a unit vector
		float fov; // its widest field of view, radians
	};
	void step(const Step &s);
	// A blow, `seconds` long, from now: its arms raised and brought down (the server's, as its object's animation).
	void strike(float seconds);
	// A hit taken: it flashes red and flinches, harder the more of its health it cost (0–1).
	void hurt(float share);
	void light(video::SColor colour);
	scene::ISceneNode *node() const; // what it's drawn as: the object's scene node

private:
	fauna::Creature m_creature;
	fauna::Rig m_rig;
	fauna::Model m_model;
	fauna::Walker m_walker;
	std::optional<v3f> m_was; // where it was last frame
	v3f m_moving;             // nodes/s, smoothed
	float m_blow = -1, m_blow_for = 1; // s into a blow (−1: none), and how long it lasts
	float m_hurt = 0;                  // 0–1: what's left of a hit's flash and flinch
	float m_owed = 0;                  // s since it was last posed: one far away or out of sight is posed less often
	scene::ISceneNode *m_parent; // the object's frame
	std::function<void(scene::ISceneNode *)> m_material;
	video::ITexture *m_white;
	video::SColor m_light = video::SColor(255, 255, 255, 255);
	scene::SMesh *m_mesh;
	scene::IMeshSceneNode *m_node;

	void dress(); // its node's materials: the object's shader, its texture, its light
};
