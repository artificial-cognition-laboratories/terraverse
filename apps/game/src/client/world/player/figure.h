// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/entities/figure/figure.h"
#include "library/universe/form/voxels/voxels.h"
#include <ISceneNode.h>
#include <SColor.h>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

class Carried;
namespace moving { struct Works; }
namespace worn { struct Piece; }
namespace scene { class IMeshSceneNode; class ISceneManager; }
namespace video { class ITexture; }

/*
	A player's figure (sprint 58, visual "body"; jointed in sprint 115): a body
	of blocks in a person's proportions. Hips and chest with a waist between,
	head, upper arms and forearms with block hands, thighs and shins. It only
	shows figure::Poser's joints: movement is the animation.
*/
class Figure
{
public:
	// Under `parent` (the entity's frame: +z forward, feet at 0), its boxes
	// textured `white` and coloured, each made a material by `material`.
	Figure(scene::ISceneManager *smgr, scene::ISceneNode *parent, video::ITexture *white,
			const std::function<void(scene::ISceneNode *)> &material, const figure::Library &motion);
	~Figure();
	Figure(const Figure &) = delete;
	Figure &operator=(const Figure &) = delete;

	// What the entity's drawn as: hiding it hides the figure.
	scene::ISceneNode *root() const { return m_root; }

	// The ground's height against the feet at a place in the figure's frame (nodes).
	using Ground = std::function<float(v3f)>;
	// What keeps a ball at a place in the figure's frame out of solid things: how far to move it (nodes).
	using Clear = std::function<v3f(v3f, float)>;
	// (The head looks along the view exactly, whatever the body under it is doing.)
	// Posed after `dtime` moving at `velocity` (nodes/s, the figure's own
	// frame: +z ahead), looking `pitch` (radians, + down), in the air or not,
	// held as `stance`, the view having gone `turned` (radians) right; `face`: on a wall, its hips that far from the view;
	// `tilt`: leaned over sideways (radians, + to its left). `grip`: its hands on something, in the figure's frame (nodes).
	void pose(float dtime, v3f velocity, float pitch, bool airborne, figure::Stance stance, float turned, std::optional<float> face, float tilt, const figure::Contacts &contacts, const Ground &ground, const Clear &clear);
	// Lit as its place is (the entity's light).
	void light(video::SColor colour);
	// Seen from inside its own head: no head, the rest as it is, so you see your hands and feet.
	void hideHead(bool hide);
	// Its bones as it was posed last (figure::eachBone reads them).
	const figure::Bones &bones() const { return m_posing.last(); }
	// Where the head is, in the scene.
	v3f headAt() const;
	// A punch or kick that landed this pose: which, with which side, and where (the figure's frame, nodes). What
	// hit detection will go by.
	const std::optional<figure::Hit> &hit() const { return m_posing.hit(); }
	// How it's posing: what it plays and how it was last posed (the debugger's Body tab shows it).
	const figure::Posing &posing() const { return m_posing; }
	void lift(float nodes) { m_lift = nodes; } // drawn this far above where it is (StepEase)
	// Something in its right hand, at its true size (an item's voxels), or nothing. It moves with the hand.
	// A gun (its voxels say how it's carried: voxels::Handles) is brought up to the eye, both arms on it (figure::aim).
	// `works`: a gun's, how its parts move (none: it's all one).
	void hold(const voxels::Voxels *thing, const moving::Works *works);
	// These on its body, in place of what it wore (sprint 205): each moves with its bone, one on the head hidden with it.
	void wear(const std::vector<const worn::Piece *> &pieces);
	// Down the sights or at the hip: a gun held is raised to the eye, or lowered, over a moment.
	enum class Sights : u8 { HIP, DOWN };
	void sights(Sights s) { m_sights_wanted = s; }
	// What it holds raised to turn a blow, or lowered, over a moment (sprint 208).
	void guard(bool up) { m_guarding = up; }
	// How far down the sights it is (0 at the hip, 1 down them): what the view zooms by.
	float sightsAt() const { return m_carried ? m_sights : 0.f; }
	// The gun it holds, to be told what it's doing; null holding none.
	Carried *carried() const { return m_carried.get(); }
	// It holds a gun it brings up to the eye.
	bool carries() const { return m_carried != nullptr; }
	// Looking down a scope: nothing of it's in the way.
	void scoped(bool is);
	// The far end of what it holds, as drawn this frame: in the scene (BS, about the camera offset). None when
	// it holds nothing. Where a held thing's effect comes from (an aura, a staff's spark: sprint 189).
	std::optional<v3f> heldTip() const;

private:
	struct Limb
	{
		scene::ISceneNode *pivot;   // turns at the joint
		scene::IMeshSceneNode *box;
		video::SColor dye; // its own, with nothing worn on it
	};
	Limb &boneOf(u8 bone, int side); // of worn::BONES
	void dress(scene::IMeshSceneNode *node); // drawn and lit as its boxes are
	Limb limb(scene::ISceneNode *parent, v3f joint, v3f size, v3f centre, video::SColor colour);

	scene::ISceneManager *m_smgr;
	video::ITexture *m_white;
	std::function<void(scene::ISceneNode *)> m_material;
	scene::ISceneNode *m_root;
	scene::ISceneNode *m_lower; // hips and legs, which turn from the view
	Limb m_hips, m_chest, m_head;
	Limb m_thighs[2], m_shins[2], m_upper_arms[2], m_forearms[2], m_hands[2];
	std::vector<scene::IMeshSceneNode *> m_boxes;
	std::vector<scene::IMeshSceneNode *> m_worn; // what it wears, each in its bone's pivot; in m_boxes too
	video::SColor m_light{ 255, 255, 255, 255 };   // the last light: what a thing picked up is lit by
	v3f m_held_tip;                          // its far end from the fist, in its own frame (BS)
	scene::IMeshSceneNode *m_held = nullptr; // in the right hand's pivot ; drawn and lit as a box is
	std::unique_ptr<Carried> m_carried;      // a gun held
	Sights m_sights_wanted = Sights::HIP;
	float m_sights = 0;                      // 0..1, easing toward what's wanted
	bool m_guarding = false;
	float m_guard = 0;                       // 0..1, the same
	figure::Posing m_posing;
	float m_lift = 0;
};
